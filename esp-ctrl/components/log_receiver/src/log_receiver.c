#include "log_receiver.h"

#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "app_config.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

static const char *TAG = "log_receiver";

typedef struct {
    log_receiver_entry_t entries[APP_LOG_MAX_ENTRIES];
    size_t head;
    size_t count;
    int64_t last_activity_ms;
    SemaphoreHandle_t mutex;
} log_store_t;

static log_store_t s_log_store;
static bool s_started;

static void log_receiver_store_line(const char *line)
{
    size_t index = 0;

    if (line == NULL || s_log_store.mutex == NULL) {
        return;
    }

    xSemaphoreTake(s_log_store.mutex, portMAX_DELAY);

    index = (s_log_store.head + s_log_store.count) % APP_LOG_MAX_ENTRIES;
    if (s_log_store.count == APP_LOG_MAX_ENTRIES) {
        index = s_log_store.head;
        s_log_store.head = (s_log_store.head + 1) % APP_LOG_MAX_ENTRIES;
    } else {
        s_log_store.count++;
    }

    s_log_store.entries[index].timestamp_ms = esp_timer_get_time() / 1000;
    strlcpy(s_log_store.entries[index].message, line, sizeof(s_log_store.entries[index].message));
    s_log_store.last_activity_ms = s_log_store.entries[index].timestamp_ms;

    xSemaphoreGive(s_log_store.mutex);
}

static void log_receiver_task(void *arg)
{
    (void) arg;

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(APP_LOG_UDP_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    char rx_buffer[APP_LOG_ENTRY_MAX_LEN];

    if (sock < 0) {
        ESP_LOGE(TAG, "Failed to create UDP socket");
        vTaskDelete(NULL);
        return;
    }

    if (bind(sock, (struct sockaddr *) &addr, sizeof(addr)) != 0) {
        ESP_LOGE(TAG, "Failed to bind UDP port %d", APP_LOG_UDP_PORT);
        closesocket(sock);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Listening for camera logs on UDP %d", APP_LOG_UDP_PORT);

    while (true) {
        int len = recvfrom(sock, rx_buffer, sizeof(rx_buffer) - 1, 0, NULL, NULL);
        if (len < 0) {
            ESP_LOGW(TAG, "recvfrom failed");
            continue;
        }

        rx_buffer[len] = '\0';
        log_receiver_store_line(rx_buffer);
        ESP_LOGI(TAG, "Camera log: %s", rx_buffer);
    }
}

esp_err_t log_receiver_start(void)
{
    if (s_started) {
        return ESP_OK;
    }

    s_log_store.mutex = xSemaphoreCreateMutex();
    if (s_log_store.mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }

    if (xTaskCreate(log_receiver_task, "log_receiver", 4096, NULL, 5, NULL) != pdPASS) {
        vSemaphoreDelete(s_log_store.mutex);
        s_log_store.mutex = NULL;
        return ESP_ERR_NO_MEM;
    }

    s_started = true;
    return ESP_OK;
}

size_t log_receiver_get_entries(log_receiver_entry_t *entries, size_t max_entries)
{
    size_t to_copy = 0;
    size_t start_index = 0;

    if (entries == NULL || max_entries == 0 || s_log_store.mutex == NULL) {
        return 0;
    }

    xSemaphoreTake(s_log_store.mutex, portMAX_DELAY);

    to_copy = (s_log_store.count < max_entries) ? s_log_store.count : max_entries;
    start_index = (s_log_store.head + s_log_store.count - to_copy) % APP_LOG_MAX_ENTRIES;

    for (size_t i = 0; i < to_copy; ++i) {
        size_t source_index = (start_index + i) % APP_LOG_MAX_ENTRIES;
        entries[i] = s_log_store.entries[source_index];
    }

    xSemaphoreGive(s_log_store.mutex);
    return to_copy;
}

int64_t log_receiver_get_last_activity_ms(void)
{
    int64_t last_activity_ms = 0;

    if (s_log_store.mutex == NULL) {
        return 0;
    }

    xSemaphoreTake(s_log_store.mutex, portMAX_DELAY);
    last_activity_ms = s_log_store.last_activity_ms;
    xSemaphoreGive(s_log_store.mutex);

    return last_activity_ms;
}
