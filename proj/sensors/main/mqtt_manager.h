#pragma once

#include "esp_err.h"
#include "sensors.h"

esp_err_t mqtt_manager_init(void);
esp_err_t mqtt_manager_publish(const sensor_data_t *data);