#pragma once

#include <stdbool.h>

#include "esp_camera.h"
#include "esp_err.h"
#include "sensor.h"

/*
 * Pin mapping aligned with the ESP32S3-Cam vendor tutorial in docs and the
 * ESP32-S3 board definitions shipped with esp32-camera.
 */
#define CAM_PIN_PWDN    -1
#define CAM_PIN_RESET   -1
#define CAM_PIN_XCLK    15
#define CAM_PIN_SIOD    4
#define CAM_PIN_SIOC    5

#define CAM_PIN_D0      11
#define CAM_PIN_D1      9
#define CAM_PIN_D2      8
#define CAM_PIN_D3      10
#define CAM_PIN_D4      12
#define CAM_PIN_D5      18
#define CAM_PIN_D6      17
#define CAM_PIN_D7      16
#define CAM_PIN_VSYNC   6
#define CAM_PIN_HREF    7
#define CAM_PIN_PCLK    13

#define CAM_XCLK_FREQ_HZ            15000000
#define CAM_DEFAULT_FRAME_SIZE      FRAMESIZE_VGA
#define CAM_DEFAULT_PIXEL_FORMAT    PIXFORMAT_JPEG
#define CAM_DEFAULT_JPEG_QUALITY    12
#define CAM_DEFAULT_FB_COUNT        2
#define CAM_FALLBACK_FRAME_SIZE     FRAMESIZE_QVGA
#define CAM_FALLBACK_PIXEL_FORMAT   PIXFORMAT_RGB565
#define CAM_FALLBACK_FB_COUNT       1

typedef struct {
    bool ready;
    esp_err_t last_error;
    pixformat_t pixel_format;
    uint16_t width;
    uint16_t height;
    uint8_t fb_count;
    uint16_t sensor_pid;
} camera_runtime_status_t;

esp_err_t camera_init(void);
camera_fb_t *camera_acquire_frame(void);
void camera_release_frame(camera_fb_t *frame);
sensor_t *camera_get_sensor(void);
esp_err_t camera_get_status(camera_runtime_status_t *status);
const char *camera_pixel_format_name(pixformat_t pixel_format);
