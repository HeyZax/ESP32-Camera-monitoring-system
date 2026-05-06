#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APP_SOFTAP_SSID              "CTRL-BOARD"
#define APP_SOFTAP_PASSWORD          "12345678"
#define APP_SOFTAP_CHANNEL           6
#define APP_SOFTAP_MAX_CONNECTIONS   4
#define APP_SOFTAP_IP                "192.168.4.1"
#define APP_SOFTAP_GW                "192.168.4.1"
#define APP_SOFTAP_NETMASK           "255.255.255.0"
#define APP_SOFTAP_DHCP_START_IP     "192.168.4.3"
#define APP_SOFTAP_DHCP_END_IP       "192.168.4.100"

#define APP_CAMERA_IP                "192.168.4.2"
#define APP_CAMERA_STATUS_URL        "http://192.168.4.2/status.json"
#define APP_CAMERA_CAPTURE_URL       "http://192.168.4.2/capture.jpg"

#define APP_LOG_UDP_PORT             3333
#define APP_LOG_MAX_ENTRIES          64
#define APP_LOG_ENTRY_MAX_LEN        160

#define APP_STATUS_CACHE_MS          3000
#define APP_CAMERA_STATUS_POLL_MS    3000
#define APP_CAMERA_ONLINE_WINDOW_MS  15000
#define APP_HTTP_CLIENT_TIMEOUT_MS   5000
#define APP_HTTP_CAPTURE_TIMEOUT_MS  15000
#define APP_HTTP_STREAM_CHUNK_SIZE   1024
#define APP_CAMERA_STATUS_MAX_LEN    2048
#define APP_LAST_ERROR_MAX_LEN       128
#define APP_CAMERA_POLL_STACK_SIZE   8192

#define APP_SPIFFS_PARTITION_LABEL   "spiffs"
#define APP_SPIFFS_BASE_PATH         "/spiffs"
#define APP_WEB_ROOT_DIR             "/spiffs/html"

#define APP_HTTPD_STACK_SIZE         16384
