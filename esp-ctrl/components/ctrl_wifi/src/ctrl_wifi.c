#include "ctrl_wifi.h"

#include <string.h>

#include "app_config.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "apps/dhcpserver/dhcpserver.h"
#include "lwip/inet.h"

static const char *TAG = "ctrl_wifi";

static int s_station_count;

static void ctrl_wifi_event_handler(void *arg,
                                    esp_event_base_t event_base,
                                    int32_t event_id,
                                    void *event_data)
{
    (void) arg;
    (void) event_data;

    if (event_base != WIFI_EVENT) {
        return;
    }

    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        s_station_count++;
        ESP_LOGI(TAG, "Station connected, total=%d", s_station_count);
    } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        if (s_station_count > 0) {
            s_station_count--;
        }
        ESP_LOGI(TAG, "Station disconnected, total=%d", s_station_count);
    }
}

static esp_err_t ctrl_wifi_configure_ip(esp_netif_t *ap_netif)
{
    esp_netif_ip_info_t ip_info = {0};
    dhcps_lease_t lease = {0};

    ip_info.ip.addr = ipaddr_addr(APP_SOFTAP_IP);
    ip_info.gw.addr = ipaddr_addr(APP_SOFTAP_GW);
    ip_info.netmask.addr = ipaddr_addr(APP_SOFTAP_NETMASK);
    lease.enable = true;
    lease.start_ip.addr = ipaddr_addr(APP_SOFTAP_DHCP_START_IP);
    lease.end_ip.addr = ipaddr_addr(APP_SOFTAP_DHCP_END_IP);

    ESP_ERROR_CHECK(esp_netif_dhcps_stop(ap_netif));
    ESP_ERROR_CHECK(esp_netif_set_ip_info(ap_netif, &ip_info));
    ESP_ERROR_CHECK(esp_netif_dhcps_option(ap_netif,
                                           ESP_NETIF_OP_SET,
                                           ESP_NETIF_REQUESTED_IP_ADDRESS,
                                           &lease,
                                           sizeof(lease)));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(ap_netif));

    ESP_LOGI(TAG,
             "DHCP pool configured: %s - %s, camera stays static at %s",
             APP_SOFTAP_DHCP_START_IP,
             APP_SOFTAP_DHCP_END_IP,
             APP_CAMERA_IP);
    return ESP_OK;
}

esp_err_t ctrl_wifi_start_softap(void)
{
    static bool s_netif_initialized;
    static bool s_event_loop_initialized;

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    wifi_config_t ap_config = {
        .ap = {
            .ssid = APP_SOFTAP_SSID,
            .password = APP_SOFTAP_PASSWORD,
            .ssid_len = strlen(APP_SOFTAP_SSID),
            .channel = APP_SOFTAP_CHANNEL,
            .max_connection = APP_SOFTAP_MAX_CONNECTIONS,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false,
            },
        },
    };
    esp_netif_t *ap_netif = NULL;

    if (!s_netif_initialized) {
        ESP_ERROR_CHECK(esp_netif_init());
        s_netif_initialized = true;
    }

    if (!s_event_loop_initialized) {
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        s_event_loop_initialized = true;
    }

    ap_netif = esp_netif_create_default_wifi_ap();
    if (ap_netif == NULL) {
        ESP_LOGE(TAG, "Failed to create AP netif");
        return ESP_FAIL;
    }

    ESP_ERROR_CHECK(ctrl_wifi_configure_ip(ap_netif));
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT,
                                               ESP_EVENT_ANY_ID,
                                               &ctrl_wifi_event_handler,
                                               NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "SoftAP started: ssid=%s ip=%s", APP_SOFTAP_SSID, APP_SOFTAP_IP);
    return ESP_OK;
}

int ctrl_wifi_get_station_count(void)
{
    return s_station_count;
}
