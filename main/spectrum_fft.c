#include "spectrum_fft.h"
#include "sdkconfig.h"

#include <math.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "dl_rfft.h"

#define FFT_SIZE      CONFIG_FFT_SIZE
#define NUM_BINS      CONFIG_FFT_NUM_BINS
#define SMOOTH_ALPHA  (1.0f - (CONFIG_FFT_SMOOTHING / 100.0f))
#define SAMPLE_RATE   CONFIG_FFT_AUDIO_SAMPLE_RATE

static const char *TAG = "spectrum_fft";

static dl_fft_f32_t *s_fft = NULL;
static float *s_fft_buf = NULL;
static float *s_window = NULL;
static float s_bins[NUM_BINS];
static float s_band_edges[NUM_BINS + 1];
static float s_agc_level = 1.0f;
static uint32_t s_log_tick = 0;

static inline float bin_magnitude(const float *data, int k)
{
    float re, im;
    if (k == 0) {
        re = data[0];
        im = 0.0f;
    } else if (k == FFT_SIZE / 2) {
        re = data[1];
        im = 0.0f;
    } else {
        re = data[2 * k];
        im = data[2 * k + 1];
    }
    return sqrtf(re * re + im * im);
}

static void compute_band_edges(void)
{
    /* INMP441 has a natural high-pass response with a -3 dB point around 60 Hz.
       With FFT_SIZE=1024 the first usable non-DC bin is at ~43 Hz, so start
       the lowest display band at 80 Hz to give bin0 and bin1 real energy. */
    float min_freq = 80.0f;
    float max_freq = (float)SAMPLE_RATE / 2.0f;
    if (max_freq > 10000.0f) {
        max_freq = 10000.0f;
    }

    float log_min = log10f(min_freq);
    float log_max = log10f(max_freq);
    for (int i = 0; i <= NUM_BINS; i++) {
        float t = (float)i / (float)NUM_BINS;
        float freq = powf(10.0f, log_min + t * (log_max - log_min));
        s_band_edges[i] = freq;
    }
}

esp_err_t spectrum_init(void)
{
    if (FFT_SIZE < 64 || (FFT_SIZE & (FFT_SIZE - 1)) != 0) {
        ESP_LOGE(TAG, "FFT_SIZE must be a power of two and >= 64");
        return ESP_ERR_INVALID_ARG;
    }

    s_fft = dl_rfft_f32_init(FFT_SIZE, MALLOC_CAP_8BIT);
    if (s_fft == NULL) {
        ESP_LOGE(TAG, "Failed to initialize RFFT");
        return ESP_ERR_NO_MEM;
    }

    s_fft_buf = (float *)heap_caps_aligned_alloc(16, FFT_SIZE * sizeof(float), MALLOC_CAP_8BIT);
    if (s_fft_buf == NULL) {
        dl_rfft_f32_deinit(s_fft);
        s_fft = NULL;
        return ESP_ERR_NO_MEM;
    }

    s_window = (float *)heap_caps_malloc(FFT_SIZE * sizeof(float), MALLOC_CAP_8BIT);
    if (s_window == NULL) {
        heap_caps_free(s_fft_buf);
        s_fft_buf = NULL;
        dl_rfft_f32_deinit(s_fft);
        s_fft = NULL;
        return ESP_ERR_NO_MEM;
    }

    for (int i = 0; i < FFT_SIZE; i++) {
        s_window[i] = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * i / (FFT_SIZE - 1));
    }

    memset(s_bins, 0, sizeof(s_bins));
    s_agc_level = 1.0f;
    compute_band_edges();

    ESP_LOGI(TAG, "Spectrum FFT initialized: size=%d, bins=%d, sample_rate=%d",
             FFT_SIZE, NUM_BINS, SAMPLE_RATE);
    return ESP_OK;
}

void spectrum_feed_samples(const int16_t *samples, size_t count)
{
    if (s_fft == NULL || s_fft_buf == NULL || samples == NULL || count == 0) {
        return;
    }

    size_t frames = count;
    if (frames > FFT_SIZE) {
        frames = FFT_SIZE;
    }

    /* Apply Hann window and convert to float. */
    for (size_t i = 0; i < FFT_SIZE; i++) {
        if (i < frames) {
            s_fft_buf[i] = (float)samples[i] * s_window[i];
        } else {
            s_fft_buf[i] = 0.0f;
        }
    }

    esp_err_t ret = dl_rfft_f32_run(s_fft, s_fft_buf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "RFFT run failed: %s", esp_err_to_name(ret));
        return;
    }

    /* Compute peak magnitudes per display bin. */
    float new_bins[NUM_BINS];
    memset(new_bins, 0, sizeof(new_bins));

    float bin_resolution = (float)SAMPLE_RATE / (float)FFT_SIZE;
    int bin_idx = 0;

    for (int k = 1; k < FFT_SIZE / 2; k++) {
        float freq = (float)k * bin_resolution;
        if (freq < s_band_edges[0]) {
            continue;
        }
        if (freq > s_band_edges[NUM_BINS]) {
            break;
        }

        while (bin_idx < NUM_BINS && freq >= s_band_edges[bin_idx + 1]) {
            bin_idx++;
        }
        if (bin_idx >= NUM_BINS) {
            break;
        }

        float mag = bin_magnitude(s_fft_buf, k);
        if (mag > new_bins[bin_idx]) {
            new_bins[bin_idx] = mag;
        }
    }

    /* AGC: track a slow-decaying peak level. Loud sounds update immediately,
       quiet sounds decay slowly so the display stays responsive. */
    float frame_max = 0.0f;
    for (int b = 0; b < NUM_BINS; b++) {
        if (new_bins[b] > frame_max) {
            frame_max = new_bins[b];
        }
    }

    /* Soft noise gate: below this level we are just seeing environmental
       noise.  Scale it down heavily so that quiet noise produces only tiny
       bars while real music remains visible. */
    const float silence_gate = 1500000.0f;
    if (frame_max < silence_gate) {
        float suppress = 0.02f + 0.08f * (frame_max / silence_gate);
        if (suppress > 0.1f) {
            suppress = 0.1f;
        }
        for (int b = 0; b < NUM_BINS; b++) {
            new_bins[b] *= suppress;
        }
        frame_max *= suppress;
    }

    /* Even above the gate, slightly attenuate the lowest bands where most of
       the unwanted mechanical/electrical noise sits. */
    const float low_band_weight[] = {0.65f, 0.8f, 0.95f, 1.0f};
    for (int b = 0; b < 4 && b < NUM_BINS; b++) {
        new_bins[b] *= low_band_weight[b];
    }

    const float noise_floor = 50000.0f;  /* magnitude units */
    const float gamma = 0.55f;

    if (frame_max > s_agc_level) {
        s_agc_level = frame_max;  /* fast attack */
    } else {
        s_agc_level *= 0.98f;     /* faster decay to recover from noise bursts */
        if (s_agc_level < noise_floor) {
            s_agc_level = noise_floor;
        }
    }

    float norm = 1.0f / s_agc_level;

    for (int b = 0; b < NUM_BINS; b++) {
        float target = new_bins[b] * norm;
        if (target < 0.0f) {
            target = 0.0f;
        }
        if (target > 1.0f) {
            target = 1.0f;
        }
        target = powf(target, gamma);

        s_bins[b] = (1.0f - SMOOTH_ALPHA) * s_bins[b] + SMOOTH_ALPHA * target;
    }

    /* Debug log every 2 seconds. */
    uint32_t now = xTaskGetTickCount();
    if (now - s_log_tick > pdMS_TO_TICKS(2000)) {
        ESP_LOGI(TAG, "frame_max=%.1f agc=%.1f bins=[%.2f %.2f %.2f ... %.2f %.2f %.2f]",
                 frame_max, s_agc_level,
                 s_bins[0], s_bins[1], s_bins[2],
                 s_bins[NUM_BINS - 3], s_bins[NUM_BINS - 2], s_bins[NUM_BINS - 1]);
        s_log_tick = now;
    }
}

const float *spectrum_get_bins(void)
{
    return s_bins;
}

int spectrum_get_bin_count(void)
{
    return NUM_BINS;
}
