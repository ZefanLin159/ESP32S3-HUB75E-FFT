#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t mic_hal_init(void);

esp_err_t mic_hal_read(int16_t *samples, size_t count, size_t *read_count);

#ifdef __cplusplus
}
#endif
