#include "display_task.h"
#include "spectrum_fft.h"
#include "hub75e_driver.h"
#include "ui_draw.h"
#include "sdkconfig.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define DISPLAY_TASK_STACK_SIZE (4 * 1024)
#define DISPLAY_TASK_PRIORITY   10
#define DISPLAY_PERIOD_MS       (1000 / CONFIG_FFT_DISPLAY_FPS)

static const char *TAG = "display_task";

static void display_task(void *arg)
{
    (void)arg;

    while (1) {
        uint16_t *fb = hub75e_driver_get_framebuffer();
        if (fb != NULL) {
            ui_clear(fb, HUB75E_WIDTH, HUB75E_HEIGHT, ui_rgb(0, 0, 0));

            const float *bins = spectrum_get_bins();
            int bin_count = spectrum_get_bin_count();

            ui_draw_spectrum_bars(fb, HUB75E_WIDTH, HUB75E_HEIGHT, bins, bin_count);
        }

        hub75e_driver_refresh();
        vTaskDelay(pdMS_TO_TICKS(DISPLAY_PERIOD_MS));
    }
}

esp_err_t display_task_init(void)
{
    esp_err_t ret = hub75e_driver_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize HUB75E driver: %s", esp_err_to_name(ret));
        return ret;
    }

    BaseType_t task = xTaskCreatePinnedToCore(
        display_task,
        "display_task",
        DISPLAY_TASK_STACK_SIZE,
        NULL,
        DISPLAY_TASK_PRIORITY,
        NULL,
        1
    );
    if (task != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "Display task initialized");
    return ESP_OK;
}
