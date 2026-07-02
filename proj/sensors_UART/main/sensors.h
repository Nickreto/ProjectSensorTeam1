#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifndef CONFIG_SENSOR_SIMULATION_MODE
#define SIMULATION_MODE 0
#else
#define SIMULATION_MODE CONFIG_SENSOR_SIMULATION_MODE
#endif

#ifndef CONFIG_SENSOR_PIN_TRIG
#define PIN_TRIG 40
#else
#define PIN_TRIG CONFIG_SENSOR_PIN_TRIG
#endif

#ifndef CONFIG_SENSOR_PIN_ECHO
#define PIN_ECHO 41
#else
#define PIN_ECHO CONFIG_SENSOR_PIN_ECHO
#endif

#ifndef CONFIG_SENSOR_PIN_OW
#define PIN_OW 14
#else
#define PIN_OW CONFIG_SENSOR_PIN_OW
#endif

#ifndef CONFIG_SENSOR_PIN_DOOR
#define PIN_DOOR 15
#else
#define PIN_DOOR CONFIG_SENSOR_PIN_DOOR
#endif

#ifndef CONFIG_SENSOR_PIN_LIGHT_ADC
#define PIN_LIGHT_ADC 8
#else
#define PIN_LIGHT_ADC CONFIG_SENSOR_PIN_LIGHT_ADC
#endif

typedef struct {
    float temperature;
    float light;
    float distance;
    bool door_open;
    uint64_t timestamp_ms;
} sensor_data_t;

esp_err_t sensors_init(void);
esp_err_t sensors_read(sensor_data_t *out);
void sensors_deinit(void);