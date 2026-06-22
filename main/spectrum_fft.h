#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t spectrum_init(void);

void spectrum_feed_samples(const int16_t *samples, size_t count);

const float *spectrum_get_bins(void);

int spectrum_get_bin_count(void);

#ifdef __cplusplus
}
#endif
