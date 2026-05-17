#include "network.h"
#include "esp_eth.h"
#include "esp_eth_mac.h"
#include "esp_eth_mac_esp.h"
#include "esp_eth_phy.h"
#include "esp_eth_netif_glue.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ethernet_init";
static esp_eth_handle_t s_eth_handle = NULL;
static esp_netif_t *s_eth_netif = NULL;

esp_err_t ethernet_connect(void)
{
    s_eth_netif = esp_netif_new(&(esp_netif_config_t)ESP_NETIF_DEFAULT_ETH());
    if (s_eth_netif == NULL) {
        ESP_LOGE(TAG, "Ошибка создания esp_netif");
        return ESP_FAIL;
    }

    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_esp32_emac_config_t emac_config = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&emac_config, &mac_config);
    if (mac == NULL) {
        ESP_LOGE(TAG, "Ошибка создания MAC");
        return ESP_FAIL;
    }

    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = 0;
    phy_config.reset_gpio_num = -1;
    esp_eth_phy_t *phy = esp_eth_phy_new_generic(&phy_config);
    if (phy == NULL) {
        ESP_LOGE(TAG, "Ошибка создания PHY");
        return ESP_FAIL;
    }

    esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
    esp_err_t ret = esp_eth_driver_install(&eth_config, &s_eth_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Ошибка установки драйвера: %s", esp_err_to_name(ret));
        return ret;
    }

    esp_eth_netif_glue_handle_t glue = esp_eth_new_netif_glue(s_eth_handle);
    if (glue == NULL) {
        ESP_LOGE(TAG, "Ошибка создания netif glue");
        return ESP_FAIL;
    }
    esp_netif_attach(s_eth_netif, glue);

    ret = esp_eth_start(s_eth_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Ошибка запуска: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Ожидание IP-адреса...");
    int retry = 0;
    esp_netif_ip_info_t ip_info;
    while (retry < 150) {
        esp_netif_get_ip_info(s_eth_netif, &ip_info);
        if (ip_info.ip.addr != 0) {
            ESP_LOGI(TAG, "IP-адрес: " IPSTR, IP2STR(&ip_info.ip));
            return ESP_OK;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
        retry++;
    }

    ESP_LOGE(TAG, "DHCP timeout");
    return ESP_FAIL;
}