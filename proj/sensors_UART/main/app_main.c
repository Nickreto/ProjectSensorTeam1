#include <stdio.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sensors.h"

static const char *TAG = "app";

void sensor_task(void *pvParameters)
{
    sensor_data_t data;
    while (1) {
        if (sensors_read(&data) == ESP_OK) {
            printf("{\"temp\":%.2f,\"lux\":%.2f,\"dist\":%.2f,\"door\":%i}\n",
                   data.temperature, data.light, data.distance, data.door_open);

            ESP_LOGI(TAG, "T=%.2f°C | L=%.2fLux | D=%.2fcm | Door=%i",
                     data.temperature, data.light, data.distance, data.door_open);
        } else {
            ESP_LOGE(TAG, "Ошибка чтения датчиков");
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Запуск...");
    ESP_ERROR_CHECK(sensors_init());
    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
}
