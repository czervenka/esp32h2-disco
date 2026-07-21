idf_component_register(SRCS "esp_zb_light.c" "light_driver.c"
                        INCLUDE_DIRS "."
                        PRIV_REQUIRES esp_pm nvs_flash)
