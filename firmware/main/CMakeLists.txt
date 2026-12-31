idf_component_register(
    SRCS "app.c" "input_fsm.c" "asset_reader.c" "word_store.c"
         "audio_player.c" "ui_renderer.c" "settings_store.c" "power_manager.c"
    INCLUDE_DIRS "."
    REQUIRES bsp opus nvs_flash esp_timer esp_partition esp_lcd esp_driver_gpio esp_rom esp_system
)
