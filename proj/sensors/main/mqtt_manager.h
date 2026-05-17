#pragma once
#include "esp_err.h"
#include "sensors.h"

#define MQTT_TOPIC_TEMPERATURE  "sensors/temperature"
#define MQTT_TOPIC_LIGHT        "sensors/light"
#define MQTT_TOPIC_RFID         "sensors/rfid"
#define MQTT_TOPIC_DOOR         "sensors/door"
#define MQTT_TOPIC_SONAR        "sensors/sonar"

esp_err_t mqtt_manager_init(void);
esp_err_t mqtt_manager_publish(const sensor_data_t *data);