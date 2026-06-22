idf_component_register(
    SRCS "app_main.c" "mic_hal.c" "spectrum_fft.c" "display_task.c"
    INCLUDE_DIRS "."
    REQUIRES driver nvs_flash freertos heap esp_timer espressif__dl_fft hub75e_driver ui_draw
)
