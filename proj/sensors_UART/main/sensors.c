#include "sensors.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "sensors";

__attribute__((unused)) static uint32_t sim_counter = 0;

#if SIMULATION_MODE

static float sim_float(float base, float variance) {
    float delta = ((float)(rand() % 200) - 100.0f) * variance / 100.0f;
    return base + delta;
}

static float photoresistor_read_lux(void) {
    sim_counter++;
    return sim_float(450.0f, 50.0f);
}

static float hc_sr04_read_cm(void) {
    float val = sim_float(15.0f, 15.0f);
    return (val > 1.0f) ? val : 1.0f;
}

static float ds18b20_read_temp(void) {
    return sim_float(25.0f, 1.0f);
}

static bool door_read_state(void) {
    return (rand() % 2) == 1;
}

#else /* !SIMULATION_MODE */

/* ---------- ADC для фотодиода LM393 ---------- */
static adc_oneshot_unit_handle_t adc1_handle = NULL;
static adc_cali_handle_t adc_cali_handle = NULL;
static adc_oneshot_unit_handle_t adc2_handle = NULL;

// GPIO8 = ADC1_CH7 на ESP32-S3
#define LIGHT_ADC_CHANNEL   ADC_CHANNEL_7
#define LIGHT_SAMPLE_COUNT  16

// Калибровка под конкретный модуль LM393
#define DARK_MV     3000
#define BRIGHT_MV   200
#define MAX_LUX     1000.0f

static float photoresistor_read_lux(void)
{
    if (adc1_handle == NULL) {
        ESP_LOGE(TAG, "ADC not initialized");
        return NAN;
    }

    int32_t sum_mv = 0;
    int raw;
    int voltage_mv;

    for (int i = 0; i < LIGHT_SAMPLE_COUNT; i++) {
        if (adc_oneshot_read(adc1_handle, LIGHT_ADC_CHANNEL, &raw) != ESP_OK) {
            return NAN;
        }
        if (adc_cali_raw_to_voltage(adc_cali_handle, raw, &voltage_mv) != ESP_OK) {
            return NAN;
        }
        sum_mv += voltage_mv;
    }
    int avg_mv = sum_mv / LIGHT_SAMPLE_COUNT;

    // Фоторезистор: чем ярче → тем НИЖЕ сопротивление → ВЫШЕ напряжение на делителе
    // Инвертируем: больше напряжение = больше света
    if (avg_mv <= BRIGHT_MV) return 0.0f;
    if (avg_mv >= DARK_MV)   return MAX_LUX;

    float lux = ((float)(avg_mv - BRIGHT_MV) / (float)(DARK_MV - BRIGHT_MV)) * MAX_LUX;
    return lux;
}

/* ---------- HC-SR04 (GPIO) ---------- */
static float hc_sr04_read_cm(void) {
    gpio_set_level(PIN_TRIG, 0);
    esp_rom_delay_us(2);
    gpio_set_level(PIN_TRIG, 1);
    esp_rom_delay_us(10);
    gpio_set_level(PIN_TRIG, 0);

    int timeout = 0;
    while (gpio_get_level(PIN_ECHO) == 0 && timeout < 30000) {
        esp_rom_delay_us(1);
        timeout++;
    }
    if (timeout >= 30000) return NAN;

    int64_t start = esp_timer_get_time();
    timeout = 0;
    while (gpio_get_level(PIN_ECHO) == 1 && timeout < 30000) {
        esp_rom_delay_us(1);
        timeout++;
    }
    int64_t end = esp_timer_get_time();
    int64_t duration = end - start;

    if (duration > 0 && duration < 38000) {
        return (float)duration * 0.0343f / 2.0f;
    }
    return NAN;
}

/* ---------- DS18B20 (1-Wire) ---------- */
static void ow_reset(void) {
    gpio_set_direction(PIN_OW, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_OW, 0);
    esp_rom_delay_us(480);
    gpio_set_level(PIN_OW, 1);
    gpio_set_direction(PIN_OW, GPIO_MODE_INPUT);
    esp_rom_delay_us(70);
    esp_rom_delay_us(410);
}

static void ow_write_bit(int bit) {
    gpio_set_direction(PIN_OW, GPIO_MODE_OUTPUT);
    if (bit) {
        gpio_set_level(PIN_OW, 0);
        esp_rom_delay_us(6);
        gpio_set_level(PIN_OW, 1);
        esp_rom_delay_us(64);
    } else {
        gpio_set_level(PIN_OW, 0);
        esp_rom_delay_us(60);
        gpio_set_level(PIN_OW, 1);
        esp_rom_delay_us(10);
    }
}

static int ow_read_bit(void) {
    int result;
    gpio_set_direction(PIN_OW, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_OW, 0);
    esp_rom_delay_us(2);
    gpio_set_level(PIN_OW, 1);
    gpio_set_direction(PIN_OW, GPIO_MODE_INPUT);
    esp_rom_delay_us(8);
    result = gpio_get_level(PIN_OW);
    esp_rom_delay_us(60);
    return result;
}

static void ow_write_byte(uint8_t byte) {
    for (int i = 0; i < 8; i++) {
        ow_write_bit(byte & (1 << i));
    }
}

static uint8_t ow_read_byte(void) {
    uint8_t byte = 0;
    for (int i = 0; i < 8; i++) {
        if (ow_read_bit()) byte |= (1 << i);
    }
    return byte;
}

static float ds18b20_read_temp(void) {
    ow_reset();
    ow_write_byte(0xCC);
    ow_write_byte(0x44);
    vTaskDelay(pdMS_TO_TICKS(800));
    ow_reset();
    ow_write_byte(0xCC);
    ow_write_byte(0xBE);

    uint8_t data[9];
    for (int i = 0; i < 9; i++) {
        data[i] = ow_read_byte();
    }

    int16_t raw = (int16_t)((data[1] << 8) | data[0]);
    return (float)raw * 0.0625f;
}

/* ---------- Датчик двери ---------- */
static bool door_read_state(void) {
    return gpio_get_level(PIN_DOOR) == 1;
}

#endif /* SIMULATION_MODE */

esp_err_t sensors_init(void) {
    ESP_LOGI(TAG, "Init (SIM=%d)", SIMULATION_MODE);
    srand((unsigned int)esp_timer_get_time());

#if !SIMULATION_MODE
    /* GPIO */
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIN_TRIG) | (1ULL << PIN_ECHO) |
                        (1ULL << PIN_OW)   | (1ULL << PIN_DOOR),
        .mode = GPIO_MODE_INPUT_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    gpio_set_direction(PIN_TRIG, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_ECHO, GPIO_MODE_INPUT);
    gpio_set_direction(PIN_DOOR, GPIO_MODE_INPUT);

    /* ADC1 oneshot */

    adc_oneshot_unit_init_cfg_t adc_unit_cfg = {
        .unit_id = ADC_UNIT_1,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&adc_unit_cfg, &adc1_handle));

    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, LIGHT_ADC_CHANNEL, &chan_cfg));


    /* ADC калибровка (curve fitting или line fitting в зависимости от чипа) */
    adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id = ADC_UNIT_1,
        .chan = LIGHT_ADC_CHANNEL,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&cali_cfg, &adc_cali_handle));

    ESP_LOGI(TAG, "Photoresistor initialized on ADC1_CH%d (GPIO%d)",
             LIGHT_ADC_CHANNEL, PIN_LIGHT_ADC);
#endif

    return ESP_OK;
}

esp_err_t sensors_read(sensor_data_t *out) {
    if (out == NULL) return ESP_ERR_INVALID_ARG;

    memset(out, 0, sizeof(sensor_data_t));
    out->timestamp_ms = esp_timer_get_time() / 1000;
    out->temperature  = ds18b20_read_temp();
    out->light        = photoresistor_read_lux();
    out->distance     = hc_sr04_read_cm();
    out->door_open    = door_read_state();

    return ESP_OK;
}

void sensors_deinit(void) {
#if !SIMULATION_MODE
    if (adc_cali_handle != NULL) {
        adc_cali_delete_scheme_curve_fitting(adc_cali_handle);
        adc_cali_handle = NULL;
    }
    if (adc1_handle != NULL) {
        adc_oneshot_del_unit(adc1_handle);
        adc1_handle = NULL;
    }
#endif
    ESP_LOGI(TAG, "Deinitialized");
}