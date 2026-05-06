#include "camera.h"

#include <stdbool.h>

#include "esp_log.h"

static const char *TAG = "camera";

static bool s_camera_ready;
static esp_err_t s_camera_last_error = ESP_ERR_INVALID_STATE;
static uint16_t s_sensor_pid;
static camera_config_t s_camera_config = {
    .pin_pwdn = CAM_PIN_PWDN,
    .pin_reset = CAM_PIN_RESET,
    .pin_xclk = CAM_PIN_XCLK,
    .pin_sccb_sda = CAM_PIN_SIOD,
    .pin_sccb_scl = CAM_PIN_SIOC,

    .pin_d7 = CAM_PIN_D7,
    .pin_d6 = CAM_PIN_D6,
    .pin_d5 = CAM_PIN_D5,
    .pin_d4 = CAM_PIN_D4,
    .pin_d3 = CAM_PIN_D3,
    .pin_d2 = CAM_PIN_D2,
    .pin_d1 = CAM_PIN_D1,
    .pin_d0 = CAM_PIN_D0,
    .pin_vsync = CAM_PIN_VSYNC,
    .pin_href = CAM_PIN_HREF,
    .pin_pclk = CAM_PIN_PCLK,

    .xclk_freq_hz = CAM_XCLK_FREQ_HZ,
    .ledc_timer = LEDC_TIMER_0,
    .ledc_channel = LEDC_CHANNEL_0,

    .pixel_format = CAM_DEFAULT_PIXEL_FORMAT,
    .frame_size = CAM_DEFAULT_FRAME_SIZE,

    .jpeg_quality = CAM_DEFAULT_JPEG_QUALITY,
    .fb_count = CAM_DEFAULT_FB_COUNT,
    .fb_location = CAMERA_FB_IN_PSRAM,
    .grab_mode = CAMERA_GRAB_LATEST,
};

const char *camera_pixel_format_name(pixformat_t pixel_format)
{
    switch (pixel_format) {
    case PIXFORMAT_JPEG:
        return "JPEG";
    case PIXFORMAT_RGB565:
        return "RGB565";
    case PIXFORMAT_YUV422:
        return "YUV422";
    default:
        return "UNKNOWN";
    }
}

static void set_runtime_config(pixformat_t pixel_format,
                               framesize_t frame_size,
                               uint8_t fb_count,
                               camera_grab_mode_t grab_mode)
{
    s_camera_config.pixel_format = pixel_format;
    s_camera_config.frame_size = frame_size;
    s_camera_config.fb_count = fb_count;
    s_camera_config.grab_mode = grab_mode;
}

esp_err_t camera_init(void)
{
    if (s_camera_ready) {
        s_camera_last_error = ESP_OK;
        return ESP_OK;
    }

    set_runtime_config(CAM_DEFAULT_PIXEL_FORMAT,
                       CAM_DEFAULT_FRAME_SIZE,
                       CAM_DEFAULT_FB_COUNT,
                       CAMERA_GRAB_LATEST);

    esp_err_t err = esp_camera_init(&s_camera_config);
    if (err == ESP_ERR_NOT_SUPPORTED && CAM_DEFAULT_PIXEL_FORMAT == PIXFORMAT_JPEG) {
        ESP_LOGW(TAG,
                 "Sensor-side JPEG is not supported, falling back to %s %dx%d",
                 camera_pixel_format_name(CAM_FALLBACK_PIXEL_FORMAT),
                 resolution[CAM_FALLBACK_FRAME_SIZE].width,
                 resolution[CAM_FALLBACK_FRAME_SIZE].height);

        set_runtime_config(CAM_FALLBACK_PIXEL_FORMAT,
                           CAM_FALLBACK_FRAME_SIZE,
                           CAM_FALLBACK_FB_COUNT,
                           CAMERA_GRAB_WHEN_EMPTY);
        err = esp_camera_init(&s_camera_config);
    }

    if (err != ESP_OK) {
        s_camera_last_error = err;
        ESP_LOGE(TAG, "Camera init failed: %s", esp_err_to_name(err));
        return err;
    }

    sensor_t *sensor = esp_camera_sensor_get();
    if (sensor != NULL) {
        s_sensor_pid = sensor->id.PID;
        if (sensor->id.PID == OV2640_PID) {
            sensor->set_vflip(sensor, 1);
        }
        ESP_LOGI(TAG, "Camera detected, PID=0x%04x", sensor->id.PID);
    }

    s_camera_ready = true;
    s_camera_last_error = ESP_OK;
    ESP_LOGI(TAG, "Camera ready: %s %dx%d, quality=%d, fb_count=%d",
             camera_pixel_format_name(s_camera_config.pixel_format),
             resolution[s_camera_config.frame_size].width,
             resolution[s_camera_config.frame_size].height,
             CAM_DEFAULT_JPEG_QUALITY,
             s_camera_config.fb_count);

    return ESP_OK;
}

camera_fb_t *camera_acquire_frame(void)
{
    if (!s_camera_ready) {
        ESP_LOGE(TAG, "Camera is not initialized");
        return NULL;
    }

    return esp_camera_fb_get();
}

void camera_release_frame(camera_fb_t *frame)
{
    if (frame != NULL) {
        esp_camera_fb_return(frame);
    }
}

sensor_t *camera_get_sensor(void)
{
    if (!s_camera_ready) {
        return NULL;
    }

    return esp_camera_sensor_get();
}

esp_err_t camera_get_status(camera_runtime_status_t *status)
{
    if (status == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    status->ready = s_camera_ready;
    status->last_error = s_camera_last_error;
    status->pixel_format = s_camera_config.pixel_format;
    status->width = (uint16_t)resolution[s_camera_config.frame_size].width;
    status->height = (uint16_t)resolution[s_camera_config.frame_size].height;
    status->fb_count = s_camera_config.fb_count;
    status->sensor_pid = s_sensor_pid;

    return ESP_OK;
}
