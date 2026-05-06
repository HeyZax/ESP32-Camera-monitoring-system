#include "wifi.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "camera.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_log_write.h"
#include "esp_netif.h"
#include "esp_netif_ip_addr.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "img_converters.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

static const char *TAG = "wifi";

/* Adjust these constants to match the control board AP configuration. */
#define WIFI_STA_SSID            "CTRL-BOARD"
#define WIFI_STA_PASSWORD        "12345678"
#define WIFI_STA_IP_ADDR         "192.168.4.2"
#define WIFI_STA_GATEWAY_ADDR    "192.168.4.1"
#define WIFI_STA_NETMASK_ADDR    "255.255.255.0"
#define WIFI_LOG_TARGET_IP       WIFI_STA_GATEWAY_ADDR
#define WIFI_LOG_TARGET_PORT     3333
#define LOG_QUEUE_LENGTH         24
#define LOG_LINE_MAX             192
#define STATUS_CHUNK_SIZE        256

typedef struct {
    size_t len;
    char text[LOG_LINE_MAX];
} log_item_t;

static httpd_handle_t s_http_server;
static esp_netif_t *s_sta_netif;
static bool s_wifi_started;
static bool s_sta_connected;
static bool s_sta_has_ip;
static uint8_t s_wifi_channel;
static int8_t s_wifi_rssi;
static uint16_t s_last_disconnect_reason;
static QueueHandle_t s_log_queue;
static vprintf_like_t s_original_log_vprintf;
static bool s_log_hook_installed;
static bool s_status_report_task_started;
static uint32_t s_log_udp_sent;
static uint32_t s_log_udp_dropped;
static portMUX_TYPE s_state_lock = portMUX_INITIALIZER_UNLOCKED;

static void format_ip4(const esp_ip4_addr_t *ip, char *buffer, size_t buffer_size)
{
    snprintf(buffer, buffer_size, IPSTR, IP2STR(ip));
}

static void increment_log_counter(uint32_t *counter)
{
    portENTER_CRITICAL(&s_state_lock);
    (*counter)++;
    portEXIT_CRITICAL(&s_state_lock);
}

static bool is_log_forwarding_active(void)
{
    bool active;

    portENTER_CRITICAL(&s_state_lock);
    active = s_sta_connected && s_sta_has_ip;
    portEXIT_CRITICAL(&s_state_lock);

    return active;
}

static int network_log_vprintf(const char *format, va_list args)
{
    int ret;
    va_list copy;

    va_copy(copy, args);
    if (s_original_log_vprintf != NULL) {
        ret = s_original_log_vprintf(format, args);
    } else {
        ret = vprintf(format, args);
    }

    if (s_log_hook_installed && s_log_queue != NULL && is_log_forwarding_active()) {
        log_item_t item = {
            .len = 0,
        };
        int len = vsnprintf(item.text, sizeof(item.text), format, copy);
        if (len > 0) {
            item.len = (size_t)len;
            if (item.len >= sizeof(item.text)) {
                item.len = sizeof(item.text) - 1;
            }
            if (xQueueSendToBack(s_log_queue, &item, 0) != pdPASS) {
                increment_log_counter(&s_log_udp_dropped);
            }
        }
    }

    va_end(copy);
    return ret;
}

static void log_udp_task(void *arg)
{
    int sock = -1;
    struct sockaddr_in target_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(WIFI_LOG_TARGET_PORT),
        .sin_addr.s_addr = inet_addr(WIFI_LOG_TARGET_IP),
    };

    while (true) {
        log_item_t item;

        if (xQueueReceive(s_log_queue, &item, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (!is_log_forwarding_active() || item.len == 0) {
            continue;
        }

        if (sock < 0) {
            sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
            if (sock < 0) {
                increment_log_counter(&s_log_udp_dropped);
                vTaskDelay(pdMS_TO_TICKS(200));
                continue;
            }
        }

        int sent = sendto(sock,
                          item.text,
                          item.len,
                          0,
                          (const struct sockaddr *)&target_addr,
                          sizeof(target_addr));
        if (sent < 0) {
            increment_log_counter(&s_log_udp_dropped);
        } else {
            increment_log_counter(&s_log_udp_sent);
        }
    }
}

static void status_report_task(void *arg)
{
    while (true) {
        camera_runtime_status_t camera_status = { 0 };
        uint32_t udp_sent;
        uint32_t udp_dropped;
        bool connected;
        bool has_ip;

        camera_get_status(&camera_status);

        portENTER_CRITICAL(&s_state_lock);
        connected = s_sta_connected;
        has_ip = s_sta_has_ip;
        udp_sent = s_log_udp_sent;
        udp_dropped = s_log_udp_dropped;
        portEXIT_CRITICAL(&s_state_lock);

        ESP_LOGI(TAG,
                 "Heartbeat: wifi_connected=%s has_ip=%s camera_ready=%s last_error=%s udp_sent=%u udp_dropped=%u",
                 connected ? "true" : "false",
                 has_ip ? "true" : "false",
                 camera_status.ready ? "true" : "false",
                 esp_err_to_name(camera_status.last_error),
                 (unsigned)udp_sent,
                 (unsigned)udp_dropped);

        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

static esp_err_t start_log_forwarding(void)
{
    if (s_log_hook_installed) {
        return ESP_OK;
    }

    s_log_queue = xQueueCreate(LOG_QUEUE_LENGTH, sizeof(log_item_t));
    if (s_log_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }

    BaseType_t task_ok = xTaskCreate(log_udp_task,
                                     "wifi_log_udp",
                                     4096,
                                     NULL,
                                     4,
                                     NULL);
    if (task_ok != pdPASS) {
        vQueueDelete(s_log_queue);
        s_log_queue = NULL;
        return ESP_ERR_NO_MEM;
    }

    s_original_log_vprintf = esp_log_set_vprintf(network_log_vprintf);
    s_log_hook_installed = true;

    if (!s_status_report_task_started) {
        BaseType_t status_task_ok = xTaskCreate(status_report_task,
                                                "wifi_status_report",
                                                4096,
                                                NULL,
                                                3,
                                                NULL);
        if (status_task_ok != pdPASS) {
            ESP_LOGW(TAG, "Status report task creation failed");
        } else {
            s_status_report_task_started = true;
        }
    }

    return ESP_OK;
}

static esp_err_t send_chunkf(httpd_req_t *req, const char *format, ...)
{
    char buffer[STATUS_CHUNK_SIZE];
    va_list args;

    va_start(args, format);
    int len = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    if (len < 0) {
        return ESP_FAIL;
    }

    size_t send_len = (size_t)len;
    if (send_len >= sizeof(buffer)) {
        send_len = sizeof(buffer) - 1;
    }

    return httpd_resp_send_chunk(req, buffer, send_len);
}

static esp_err_t index_handler(httpd_req_t *req)
{
    const char *body =
        "<!doctype html><html><head><meta charset=\"utf-8\">"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>ESP32 Camera Node</title>"
        "<style>"
        ":root{background:#f3f4f6;color:#111827;font-family:\"Segoe UI\",sans-serif;}"
        "body{margin:0;padding:20px;background:linear-gradient(180deg,#e0f2fe 0%,#f8fafc 100%);}"
        ".wrap{max-width:960px;margin:0 auto;display:grid;gap:16px;}"
        ".card{background:rgba(255,255,255,0.92);border:1px solid #dbeafe;border-radius:16px;padding:16px;"
        "box-shadow:0 12px 32px rgba(15,23,42,0.08);}"
        "h1{margin:0 0 8px;font-size:28px;}"
        "p{margin:4px 0 0;line-height:1.5;}"
        ".toolbar{display:flex;gap:12px;flex-wrap:wrap;align-items:center;}"
        "button{border:0;border-radius:999px;padding:10px 16px;background:#0f766e;color:#fff;font-weight:600;cursor:pointer;}"
        ".meta{font-size:14px;color:#475569;}"
        ".preview{width:100%;min-height:240px;object-fit:contain;border-radius:12px;background:#0f172a;}"
        "pre{margin:0;white-space:pre-wrap;word-break:break-word;font-size:13px;line-height:1.5;color:#0f172a;}"
        ".pill{display:inline-block;padding:4px 10px;border-radius:999px;background:#dbeafe;color:#1d4ed8;font-size:13px;font-weight:700;}"
        "</style></head><body><div class=\"wrap\">"
        "<section class=\"card\"><h1>ESP32 Camera Node</h1>"
        "<p class=\"meta\">Live preview and runtime status from the camera node.</p>"
        "<div class=\"toolbar\">"
        "<button type=\"button\" id=\"refresh\">Refresh Preview</button>"
        "<span class=\"pill\" id=\"wifi-state\">Connecting</span>"
        "<span class=\"meta\">UDP log target: " WIFI_LOG_TARGET_IP ":3333</span>"
        "</div></section>"
        "<section class=\"card\"><img id=\"preview\" class=\"preview\" alt=\"Camera preview\" src=\"/capture.jpg\"></section>"
        "<section class=\"card\"><pre id=\"status\">Loading...</pre></section>"
        "<script>"
        "const preview=document.getElementById('preview');"
        "const statusEl=document.getElementById('status');"
        "const wifiState=document.getElementById('wifi-state');"
        "function refreshPreview(){preview.src='/capture.jpg?ts='+Date.now();}"
        "async function refreshStatus(){"
        "try{"
        "const res=await fetch('/status.json?ts='+Date.now(),{cache:'no-store'});"
        "const data=await res.json();"
        "statusEl.textContent=JSON.stringify(data,null,2);"
        "wifiState.textContent=data.wifi.connected?'WiFi Connected':'WiFi Connecting';"
        "if(data.camera.ready){refreshPreview();}"
        "}catch(err){"
        "wifiState.textContent='Status Error';"
        "statusEl.textContent='Failed to fetch /status.json\\n'+String(err);"
        "}"
        "}"
        "document.getElementById('refresh').addEventListener('click',refreshPreview);"
        "preview.addEventListener('error',()=>{statusEl.textContent+='\\nPreview request failed';});"
        "refreshStatus();"
        "setInterval(refreshStatus,2000);"
        "setInterval(refreshPreview,5000);"
        "</script></body></html>";

    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    ESP_LOGI(TAG, "HTTP GET /");
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t camera_not_ready_handler(httpd_req_t *req)
{
    camera_runtime_status_t status = { 0 };
    char body[96];
    camera_get_status(&status);

    httpd_resp_set_status(req, "503 Service Unavailable");
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    snprintf(body,
             sizeof(body),
             "{\"error\":\"camera_not_ready\",\"reason\":\"%s\"}",
             esp_err_to_name(status.last_error));
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t capture_handler(httpd_req_t *req)
{
    camera_fb_t *frame;
    esp_err_t res;

    ESP_LOGI(TAG, "HTTP GET /capture.jpg");

    if (camera_get_sensor() == NULL) {
        ESP_LOGW(TAG, "Capture requested while camera is not ready");
        return camera_not_ready_handler(req);
    }

    frame = camera_acquire_frame();
    if (frame == NULL) {
        ESP_LOGE(TAG, "Frame capture failed");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "capture failed");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store, no-cache, must-revalidate");

    if (frame->format == PIXFORMAT_JPEG) {
        res = httpd_resp_send(req, (const char *)frame->buf, frame->len);
        camera_release_frame(frame);
        return res;
    }

    uint8_t *jpg_buf = NULL;
    size_t jpg_len = 0;
    bool converted = frame2jpg(frame, 80, &jpg_buf, &jpg_len);
    camera_release_frame(frame);

    if (!converted || jpg_buf == NULL) {
        ESP_LOGE(TAG, "RGB565 to JPEG conversion failed");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "jpeg conversion failed");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Capture response ready, %u bytes", (unsigned)jpg_len);
    res = httpd_resp_send(req, (const char *)jpg_buf, jpg_len);
    free(jpg_buf);
    return res;
}

static esp_err_t status_handler(httpd_req_t *req)
{
    camera_runtime_status_t camera_status = { 0 };
    esp_netif_ip_info_t ip_info = { 0 };
    wifi_ap_record_t ap_info = { 0 };
    char ip[IP4ADDR_STRLEN_MAX] = "0.0.0.0";
    char netmask[IP4ADDR_STRLEN_MAX] = "0.0.0.0";
    char gateway[IP4ADDR_STRLEN_MAX] = "0.0.0.0";
    uint32_t udp_sent;
    uint32_t udp_dropped;
    bool connected;
    bool has_ip;
    uint8_t channel;
    int8_t rssi;
    uint16_t disconnect_reason;

    camera_get_status(&camera_status);
    ESP_LOGI(TAG, "HTTP GET /status.json");

    if (s_sta_netif != NULL && esp_netif_get_ip_info(s_sta_netif, &ip_info) == ESP_OK) {
        format_ip4(&ip_info.ip, ip, sizeof(ip));
        format_ip4(&ip_info.netmask, netmask, sizeof(netmask));
        format_ip4(&ip_info.gw, gateway, sizeof(gateway));
    }
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        portENTER_CRITICAL(&s_state_lock);
        s_wifi_channel = ap_info.primary;
        s_wifi_rssi = ap_info.rssi;
        portEXIT_CRITICAL(&s_state_lock);
    }

    portENTER_CRITICAL(&s_state_lock);
    connected = s_sta_connected;
    has_ip = s_sta_has_ip;
    channel = s_wifi_channel;
    rssi = s_wifi_rssi;
    disconnect_reason = s_last_disconnect_reason;
    udp_sent = s_log_udp_sent;
    udp_dropped = s_log_udp_dropped;
    portEXIT_CRITICAL(&s_state_lock);

    httpd_resp_set_type(req, "application/json; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    if (send_chunkf(req,
                    "{"
                    "\"wifi\":{"
                    "\"ssid\":\"%s\","
                    "\"connected\":%s,"
                    "\"has_ip\":%s,"
                    "\"ip\":\"%s\","
                    "\"netmask\":\"%s\","
                    "\"gateway\":\"%s\","
                    "\"channel\":%u,"
                    "\"rssi\":%d,"
                    "\"last_disconnect_reason\":%u"
                    "},",
                    WIFI_STA_SSID,
                    connected ? "true" : "false",
                    has_ip ? "true" : "false",
                    ip,
                    netmask,
                    gateway,
                    channel,
                    rssi,
                    disconnect_reason) != ESP_OK) {
        return ESP_FAIL;
    }
    if (send_chunkf(req,
                    "\"camera\":{"
                    "\"ready\":%s,"
                    "\"last_error\":\"%s\","
                    "\"pixel_format\":\"%s\","
                    "\"width\":%u,"
                    "\"height\":%u,"
                    "\"fb_count\":%u,"
                    "\"sensor_pid\":\"0x%04x\""
                    "},",
                    camera_status.ready ? "true" : "false",
                    esp_err_to_name(camera_status.last_error),
                    camera_pixel_format_name(camera_status.pixel_format),
                    camera_status.width,
                    camera_status.height,
                    camera_status.fb_count,
                    camera_status.sensor_pid) != ESP_OK) {
        return ESP_FAIL;
    }
    if (send_chunkf(req,
                    "\"system\":{"
                    "\"uptime_ms\":%llu,"
                    "\"free_heap_bytes\":%u,"
                    "\"free_psram_bytes\":%u"
                    "},",
                    (unsigned long long)(esp_timer_get_time() / 1000ULL),
                    (unsigned)esp_get_free_heap_size(),
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM)) != ESP_OK) {
        return ESP_FAIL;
    }

    if (send_chunkf(req,
                    "\"log\":{"
                    "\"target_ip\":\"%s\","
                    "\"target_port\":%u,"
                    "\"udp_sent\":%u,"
                    "\"udp_dropped\":%u"
                    "}"
                    "}",
                    WIFI_LOG_TARGET_IP,
                    WIFI_LOG_TARGET_PORT,
                    udp_sent,
                    udp_dropped) != ESP_OK) {
        return ESP_FAIL;
    }

    return httpd_resp_send_chunk(req, NULL, 0);
}

static esp_err_t register_uri(httpd_handle_t server, const httpd_uri_t *uri)
{
    esp_err_t err = httpd_register_uri_handler(server, uri);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register %s: %s", uri->uri, esp_err_to_name(err));
    }
    return err;
}

static esp_err_t start_web_server(void)
{
    if (s_http_server != NULL) {
        return ESP_OK;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 3;
    config.stack_size = 8192;
    config.lru_purge_enable = true;

    esp_err_t err = httpd_start(&s_http_server, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server: %s", esp_err_to_name(err));
        return err;
    }

    const httpd_uri_t index_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = index_handler,
    };
    const httpd_uri_t capture_uri = {
        .uri = "/capture.jpg",
        .method = HTTP_GET,
        .handler = capture_handler,
    };
    const httpd_uri_t status_uri = {
        .uri = "/status.json",
        .method = HTTP_GET,
        .handler = status_handler,
    };

    err = register_uri(s_http_server, &index_uri);
    if (err == ESP_OK) {
        err = register_uri(s_http_server, &capture_uri);
    }
    if (err == ESP_OK) {
        err = register_uri(s_http_server, &status_uri);
    }
    if (err != ESP_OK) {
        httpd_stop(s_http_server);
        s_http_server = NULL;
    }

    return err;
}

static esp_err_t init_network_stack(void)
{
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    if (s_sta_netif == NULL) {
        s_sta_netif = esp_netif_create_default_wifi_sta();
        if (s_sta_netif == NULL) {
            return ESP_FAIL;
        }
    }

    return ESP_OK;
}

static esp_err_t configure_static_ip(void)
{
    esp_netif_ip_info_t ip_info = { 0 };
    esp_err_t err;

    esp_netif_set_ip4_addr(&ip_info.ip, 192, 168, 4, 2);
    esp_netif_set_ip4_addr(&ip_info.netmask, 255, 255, 255, 0);
    esp_netif_set_ip4_addr(&ip_info.gw, 192, 168, 4, 1);

    err = esp_netif_dhcpc_stop(s_sta_netif);
    if (err != ESP_OK && err != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) {
        return err;
    }

    return esp_netif_set_ip_info(s_sta_netif, &ip_info);
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            ESP_LOGI(TAG, "WiFi started, connecting to %s", WIFI_STA_SSID);
            esp_wifi_connect();
            return;
        }

        if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            const wifi_event_sta_disconnected_t *event = (const wifi_event_sta_disconnected_t *)event_data;

            portENTER_CRITICAL(&s_state_lock);
            s_sta_connected = false;
            s_sta_has_ip = false;
            s_last_disconnect_reason = event->reason;
            portEXIT_CRITICAL(&s_state_lock);

            ESP_LOGW(TAG, "WiFi disconnected, reason=%u; reconnecting", event->reason);
            esp_wifi_connect();
            return;
        }
    }

    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = (const ip_event_got_ip_t *)event_data;

        portENTER_CRITICAL(&s_state_lock);
        s_sta_connected = true;
        s_sta_has_ip = true;
        s_last_disconnect_reason = 0;
        portEXIT_CRITICAL(&s_state_lock);

        ESP_LOGI(TAG, "Static IP ready: " IPSTR, IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "HTTP status: http://%s/status.json", WIFI_STA_IP_ADDR);
    }
}

esp_err_t wifi_start(void)
{
    if (s_wifi_started) {
        return ESP_OK;
    }

    esp_err_t err = init_network_stack();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Network stack init failed: %s", esp_err_to_name(err));
        return err;
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "WiFi init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL);
    if (err != ESP_OK) {
        return err;
    }

    err = configure_static_ip();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Static IP config failed: %s", esp_err_to_name(err));
        return err;
    }

    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };

    memcpy(wifi_config.sta.ssid, WIFI_STA_SSID, sizeof(WIFI_STA_SSID) - 1);
    memcpy(wifi_config.sta.password, WIFI_STA_PASSWORD, sizeof(WIFI_STA_PASSWORD) - 1);

    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Set WiFi mode failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Set WiFi config failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Start WiFi failed: %s", esp_err_to_name(err));
        return err;
    }

    err = start_web_server();
    if (err != ESP_OK) {
        return err;
    }

    err = start_log_forwarding();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Start log forwarding failed: %s", esp_err_to_name(err));
        return err;
    }

    s_wifi_started = true;
    ESP_LOGI(TAG, "Camera node ready, target AP=%s", WIFI_STA_SSID);
    ESP_LOGI(TAG, "Static IP=%s netmask=%s gateway=%s",
             WIFI_STA_IP_ADDR,
             WIFI_STA_NETMASK_ADDR,
             WIFI_STA_GATEWAY_ADDR);
    ESP_LOGI(TAG, "UDP logs -> %s:%u", WIFI_LOG_TARGET_IP, WIFI_LOG_TARGET_PORT);

    return ESP_OK;
}
