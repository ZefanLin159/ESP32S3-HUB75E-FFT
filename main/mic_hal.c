#include "mic_hal.h"
#include "sdkconfig.h"

#include "freertos/FreeRTOS.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "esp_heap_caps.h"

#define MIC_I2S_PORT I2S_NUM_1
#define MIC_READ_BUF_SIZE CONFIG_FFT_SIZE

static const char *TAG = "mic_hal";
static i2s_chan_handle_t s_rx_chan = NULL;
static int32_t *s_raw_buf = NULL;

esp_err_t mic_hal_init(void)
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(MIC_I2S_PORT, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;

    esp_err_t ret = i2s_new_channel(&chan_cfg, NULL, &s_rx_chan);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create I2S RX channel: %s", esp_err_to_name(ret));
        return ret;
    }

    /* INMP441 requires Philips I2S format with 64 BCLK cycles per WS frame
       (32 BCLK per slot), 24-bit data MSB-first delayed by one BCLK cycle.
       Use stereo mode so the WS frame has the required 64 BCLK cycles, but
       enable only the slot selected by the L/R pin. */
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(CONFIG_FFT_AUDIO_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = CONFIG_FFT_MIC_BCLK_GPIO,
            .ws   = CONFIG_FFT_MIC_WS_GPIO,
            .dout = I2S_GPIO_UNUSED,
            .din  = CONFIG_FFT_MIC_DIN_GPIO,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };

#if CONFIG_FFT_MIC_SLOT_RIGHT
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_RIGHT;
#else
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
#endif

    ret = i2s_channel_init_std_mode(s_rx_chan, &std_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init I2S std mode: %s", esp_err_to_name(ret));
        return ret;
    }

    s_raw_buf = (int32_t *)heap_caps_malloc(MIC_READ_BUF_SIZE * sizeof(int32_t),
                                            MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (s_raw_buf == NULL) {
        ESP_LOGE(TAG, "Failed to allocate raw I2S buffer");
        return ESP_ERR_NO_MEM;
    }

    ret = i2s_channel_enable(s_rx_chan);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to enable I2S RX channel: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Microphone initialized on I2S port %d, sample rate %d Hz, slot=%s",
             MIC_I2S_PORT, CONFIG_FFT_AUDIO_SAMPLE_RATE,
#if CONFIG_FFT_MIC_SLOT_RIGHT
             "RIGHT"
#else
             "LEFT"
#endif
            );
    return ESP_OK;
}

esp_err_t mic_hal_read(int16_t *samples, size_t count, size_t *read_count)
{
    if (s_rx_chan == NULL || samples == NULL || read_count == NULL || s_raw_buf == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    size_t frames = count;
    if (frames > MIC_READ_BUF_SIZE) {
        frames = MIC_READ_BUF_SIZE;
    }

    size_t bytes_read = 0;
    size_t bytes_to_read = frames * sizeof(int32_t);
    esp_err_t ret = i2s_channel_read(s_rx_chan, s_raw_buf, bytes_to_read, &bytes_read, pdMS_TO_TICKS(1000));
    if (ret == ESP_ERR_TIMEOUT) {
        ESP_LOGW(TAG, "I2S read timeout, requested %u bytes, got %u", bytes_to_read, bytes_read);
    } else if (ret != ESP_OK) {
        return ret;
    }

    size_t frames_read = bytes_read / sizeof(int32_t);

    /* Debug: print first few raw 32-bit words to diagnose mic/noise issues. */
    if (frames_read > 0) {
        static uint32_t s_dbg_count = 0;
        if (s_dbg_count < 10) {
            for (size_t i = 0; i < 8 && i < frames_read; i++) {
                ESP_LOGW(TAG, "raw[%u]=0x%08lx (%ld) -> pcm[%u]=%d",
                         i, (uint32_t)s_raw_buf[i], s_raw_buf[i], i,
                         (int16_t)(s_raw_buf[i] >> 8));
            }
            s_dbg_count++;
        }
    }

    /* INMP441 gives 24-bit signed data in the upper bits of a 32-bit word.
       Shift right by 8 to get 16-bit signed samples. */
    for (size_t i = 0; i < frames_read; i++) {
        samples[i] = (int16_t)(s_raw_buf[i] >> 8);
    }

    *read_count = frames_read;
    return ESP_OK;
}
