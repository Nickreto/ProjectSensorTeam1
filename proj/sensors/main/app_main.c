#include <stdio.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sensors.h"
#include "mqtt_manager.h"
#include "network.h"

static const char *TAG = "app";

void sensor_task(void *pvParameters)
{
    sensor_data_t data;
    while (1) {
        if (sensors_read(&data) == ESP_OK) {
            mqtt_manager_publish(&data);
            ESP_LOGI(TAG, " T=%.2f°C | L=%.2fLux | D=%.2fcm | RFID=%s | DOOR=%s",
        	         data.temperature, data.light, data.distance,
        	         data.rfid_detected ? "YES" : "NO",
        	         data.door_open ? "OPEN" : "CLOSED");
        } else {
            ESP_LOGE(TAG, "Ошибка чтения датчиков");
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Запуск...");
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(ethernet_connect());
    ESP_ERROR_CHECK(sensors_init());
    mqtt_manager_init();
    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
}