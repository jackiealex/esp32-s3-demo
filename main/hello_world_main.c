#include <stdio.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_random.h"

#include "bsp/esp32_s3_touch_amoled_1_75.h"
#include "lvgl.h"

static const char *TAG = "blink";

/* Eye objects */
static lv_obj_t *left_eye;
static lv_obj_t *right_eye;
static lv_obj_t *left_pupil;
static lv_obj_t *right_pupil;
static lv_timer_t *blink_timer;

/* Eye geometry (466x466 round display) */
#define EYE_SIZE        130
#define PUPIL_SIZE       45
#define LEFT_EYE_X      118
#define RIGHT_EYE_X     218
#define EYE_Y           233

/* Blink states */
enum { BLINK_OPEN, BLINK_CLOSING, BLINK_CLOSED, BLINK_OPENING };
static int blink_state = BLINK_OPEN;
static int blink_counter = 0;

static void blink_timer_cb(lv_timer_t *timer)
{
    blink_counter++;

    switch (blink_state) {
    case BLINK_OPEN:
        /* Random blink interval: 2-5 seconds */
        if (blink_counter > 30 + (esp_random() % 40)) {
            blink_state = BLINK_CLOSING;
            blink_counter = 0;
            ESP_LOGD(TAG, "Blink closing");
        }
        break;

    case BLINK_CLOSING:
        /* Shrink eye height over 3 frames */
        {
            int32_t h = EYE_SIZE - (blink_counter * EYE_SIZE / 3);
            if (h < 6) h = 6;
            lv_obj_set_size(left_eye, EYE_SIZE, h);
            lv_obj_set_size(right_eye, EYE_SIZE, h);
            lv_obj_add_flag(left_pupil, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(right_pupil, LV_OBJ_FLAG_HIDDEN);
            if (blink_counter >= 3) {
                blink_state = BLINK_CLOSED;
                blink_counter = 0;
            }
        }
        break;

    case BLINK_CLOSED:
        /* Stay closed for 3 frames (150ms) */
        if (blink_counter >= 3) {
            blink_state = BLINK_OPENING;
            blink_counter = 0;
            ESP_LOGD(TAG, "Blink opening");
        }
        break;

    case BLINK_OPENING:
        /* Grow eye height back to full over 3 frames */
        {
            int32_t h = 6 + (blink_counter * EYE_SIZE / 3);
            if (h > EYE_SIZE) h = EYE_SIZE;
            lv_obj_set_size(left_eye, EYE_SIZE, h);
            lv_obj_set_size(right_eye, EYE_SIZE, h);
            if (blink_counter >= 3) {
                lv_obj_clear_flag(left_pupil, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clear_flag(right_pupil, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_size(left_eye, EYE_SIZE, EYE_SIZE);
                lv_obj_set_size(right_eye, EYE_SIZE, EYE_SIZE);
                blink_state = BLINK_OPEN;
                blink_counter = 0;
            }
        }
        break;
    }
}

void app_main(void)
{
    printf("=== ESP32-S3 Blinking Eyes ===\n");

    /* Print chip info */
    esp_chip_info_t chip_info;
    uint32_t flash_size;
    esp_chip_info(&chip_info);
    esp_flash_get_size(NULL, &flash_size);
    printf("Chip: %s rev v%d.%d, Flash: %" PRIu32 " MB\n",
           CONFIG_IDF_TARGET,
           chip_info.revision / 100,
           chip_info.revision % 100,
           flash_size / (1024 * 1024));

    /* Initialize display */
    printf("Init display...\n");
    lv_display_t *disp = bsp_display_start();
    if (disp == NULL) {
        ESP_LOGE(TAG, "Display init failed!");
        return;
    }
    printf("Display OK.\n");

    /* Create UI */
    if (bsp_display_lock(5000) != ESP_OK) {
        ESP_LOGE(TAG, "LVGL lock failed!");
        return;
    }

    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);

    /* Left eye (white circle) */
    left_eye = lv_obj_create(scr);
    lv_obj_set_size(left_eye, EYE_SIZE, EYE_SIZE);
    lv_obj_set_pos(left_eye, LEFT_EYE_X, EYE_Y);
    lv_obj_set_style_bg_color(left_eye, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(left_eye, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(left_eye, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_width(left_eye, 3, LV_PART_MAIN);
    lv_obj_set_style_border_color(left_eye, lv_color_hex(0x444444), LV_PART_MAIN);
    lv_obj_set_style_pad_all(left_eye, 0, LV_PART_MAIN);

    /* Left pupil (black circle) */
    left_pupil = lv_obj_create(left_eye);
    lv_obj_set_size(left_pupil, PUPIL_SIZE, PUPIL_SIZE);
    lv_obj_center(left_pupil);
    lv_obj_set_style_bg_color(left_pupil, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(left_pupil, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(left_pupil, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_width(left_pupil, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(left_pupil, 0, LV_PART_MAIN);

    /* Right eye (white circle) */
    right_eye = lv_obj_create(scr);
    lv_obj_set_size(right_eye, EYE_SIZE, EYE_SIZE);
    lv_obj_set_pos(right_eye, RIGHT_EYE_X, EYE_Y);
    lv_obj_set_style_bg_color(right_eye, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(right_eye, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(right_eye, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_width(right_eye, 3, LV_PART_MAIN);
    lv_obj_set_style_border_color(right_eye, lv_color_hex(0x444444), LV_PART_MAIN);
    lv_obj_set_style_pad_all(right_eye, 0, LV_PART_MAIN);

    /* Right pupil (black circle) */
    right_pupil = lv_obj_create(right_eye);
    lv_obj_set_size(right_pupil, PUPIL_SIZE, PUPIL_SIZE);
    lv_obj_center(right_pupil);
    lv_obj_set_style_bg_color(right_pupil, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(right_pupil, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(right_pupil, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_width(right_pupil, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(right_pupil, 0, LV_PART_MAIN);

    bsp_display_unlock();

    /* Start blink timer - fires every 50ms */
    blink_timer = lv_timer_create(blink_timer_cb, 50, NULL);

    ESP_LOGI(TAG, "Eyes ready. Blinking!");

    /* Idle */
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
