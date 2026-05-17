#include "mqtt_manager.h"
#include "mqtt_client.h"
#include "esp_log.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "mqtt_manager";
static esp_mqtt_client_handle_t s_client = NULL;

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT подключён");
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT отключён");
        break;
    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "Опубликовано, msg_id=%d", event->msg_id);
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

extern const uint8_t mosquitto_org_crt_start[] asm("_binary_mosquitto_org_crt_start");
extern const uint8_t mosquitto_org_crt_end[]   asm("_binary_mosquitto_org_crt_end");

esp_err_t mqtt_manager_init(void)
{
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = "mqtts://192.168.0.165:8883",
            .verification.certificate = (const char *)mosquitto_org_crt_start,
        },
        .credentials.username = CONFIG_MQTT_BROKER_USERNAME,
        .credentials.authentication.password = CONFIG_MQTT_BROKER_PASSWORD,
    };

    ESP_LOGI(TAG, "Свободно памяти: %" PRIu32 " байт", esp_get_free_heap_size());
    s_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_client);
    return ESP_OK;
}

static int publish_float(const char *topic, float value)
{
    char payload[32];
    snprintf(payload, sizeof(payload), "%.2f", value);
    return esp_mqtt_client_publish(s_client, topic, payload, 0, 1, 0);
}

static int publish_bool(const char *topic, bool value)
{
    char payload[8];
    snprintf(payload, sizeof(payload), "%s", value ? "true" : "false");
    return esp_mqtt_client_publish(s_client, topic, payload, 0, 1, 0);
}

esp_err_t mqtt_manager_publish(const sensor_data_t *data)
{
    if (s_client == NULL) {
        ESP_LOGE(TAG, "Клиент не инициализирован");
        return ESP_ERR_INVALID_STATE;
    }

    int msg_id;
    bool success = true;

    msg_id = publish_float(MQTT_TOPIC_TEMPERATURE, data->temperature);
    if (msg_id < 0) { success = false; }
    else { ESP_LOGI(TAG, "%s = %.2f C", MQTT_TOPIC_TEMPERATURE, data->temperature); }

    msg_id = publish_float(MQTT_TOPIC_LIGHT, data->light);
    if (msg_id < 0) { success = false; }
    else { ESP_LOGI(TAG, "%s = %.2f lux", MQTT_TOPIC_LIGHT, data->light); }

    msg_id = publish_bool(MQTT_TOPIC_RFID, data->rfid_detected);
    if (msg_id < 0) { success = false; }
    else { ESP_LOGI(TAG, "%s = %s", MQTT_TOPIC_RFID, data->rfid_detected ? "true" : "false"); }

    msg_id = publish_bool(MQTT_TOPIC_DOOR, data->door_open);
    if (msg_id < 0) { success = false; }
    else { ESP_LOGI(TAG, "%s = %s", MQTT_TOPIC_DOOR, data->door_open ? "true" : "false"); }

    msg_id = publish_float(MQTT_TOPIC_SONAR, data->distance);
    if (msg_id < 0) { success = false; }
    else { ESP_LOGI(TAG, "%s = %.2f cm", MQTT_TOPIC_SONAR, data->distance); }

    return success ? ESP_OK : ESP_FAIL;
}