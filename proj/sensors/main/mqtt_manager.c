#include "mqtt_manager.h"
#include "mqtt_client.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "mqtt_manager";
static esp_mqtt_client_handle_t s_client = NULL;

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id)
    {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT подключён к брокеру");
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT отключён");
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "Сообщение опубликовано, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            ESP_LOGI(TAG, "Ошибка TLS: 0x%x", event->error_handle->esp_tls_last_esp_err);
        } else if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
            ESP_LOGI(TAG, "Соединение отклонено: 0x%x", event->error_handle->connect_return_code);
        }
        break;

    default:
        break;
    }
}

esp_err_t mqtt_manager_init(void)
{
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = "mqtt://192.168.0.165:1883",
        .credentials.username = "projectCHERNIK",
        .credentials.authentication.password = "1234",
    };

    ESP_LOGI(TAG, "Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    s_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_client);
    return ESP_OK;
}

esp_err_t mqtt_manager_publish(const sensor_data_t *data)
{
    if (s_client == NULL) {
        ESP_LOGE(TAG, "MQTT клиент не инициализирован");
        return ESP_ERR_INVALID_STATE;
    }

    char payload[256];
    snprintf(payload, sizeof(payload),
        "{\"temperature\":%.2f,\"light\":%.2f,\"distance\":%.2f,\"rfid\":%s,\"timestamp\":%" PRIu64 "}",
        data->temperature,
        data->light,
        data->distance,
        data->rfid_detected ? "true" : "false",
        data->timestamp_ms
    );

    int msg_id = esp_mqtt_client_publish(s_client, "factory/sensors/esp32_01", payload, 0, 1, 0);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "Ошибка публикации");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Опубликовано: %s", payload);
    return ESP_OK;
}