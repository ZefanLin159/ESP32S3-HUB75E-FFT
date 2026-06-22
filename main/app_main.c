#include <stdio.h>
#include "sdkconfig.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_heap_caps.h"

#include "mic_hal.h"
#include "spectrum_fft.h"
#include "display_task.h"

#define AUDIO_TASK_STACK_SIZE   (8 * 1024)
#define AUDIO_TASK_PRIORITY     12
#define AUDIO_READ_FRAMES       CONFIG_FFT_SIZE

static const char *TAG = "app_main";

static void audio_task(void *arg)
{
    (void)arg;

    int16_t *pcm = (int16_t *)heap_caps_malloc(AUDIO_READ_FRAMES * sizeof(int16_t),
                                               MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (pcm == NULL) {
        ESP_LOGE(TAG, "Failed to allocate PCM buffer");
        vTaskDelete(NULL);
        return;
    }

    uint32_t log_tick = xTaskGetTickCount();
    while (1) {
        size_t samples_read = 0;
        esp_err_t ret = mic_hal_read(pcm, AUDIO_READ_FRAMES, &samples_read);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Microphone read error: %s", esp_err_to_name(ret));
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        if (samples_read > 0) {
            spectrum_feed_samples(pcm, samples_read);

            /* Log mic level every ~2 seconds for debugging. */
            if (xTaskGetTickCount() - log_tick > pdMS_TO_TICKS(2000)) {
                int32_t max_sample = 0;
                int32_t sum = 0;
                for (size_t i = 0; i < samples_read; i++) {
                    int32_t v = pcm[i];
                    if (v < 0) v = -v;
                    if (v > max_sample) max_sample = v;
                    sum += v;
                }
                int32_t avg_sample = sum / (int32_t)samples_read;
                ESP_LOGI(TAG, "Mic samples=%u max=%ld avg=%ld", samples_read, max_sample, avg_sample);

                /* If signal is very weak, dump first samples to diagnose. */
                if (max_sample <= 10) {
                    ESP_LOGW(TAG, "Weak signal dump:");
                    for (size_t i = 0; i < 16 && i < samples_read; i++) {
                        ESP_LOGW(TAG, "  pcm[%u] = %d", i, pcm[i]);
                    }
                }
                log_tick = xTaskGetTickCount();
            }
        }
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S3 FFT Spectrum starting...");

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(display_task_init());
    ESP_ERROR_CHECK(mic_hal_init());
    ESP_ERROR_CHECK(spectrum_init());

    BaseType_t task = xTaskCreatePinnedToCore(
        audio_task,
        "audio_task",
        AUDIO_TASK_STACK_SIZE,
        NULL,
        AUDIO_TASK_PRIORITY,
        NULL,
        0
    );
    if (task != pdPASS) {
        ESP_LOGE(TAG, "Failed to create audio task");
        return;
    }

    ESP_LOGI(TAG, "Full init complete, entering idle loop");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "Heartbeat: free heap=%lu bytes", esp_get_free_heap_size());
    }
}
