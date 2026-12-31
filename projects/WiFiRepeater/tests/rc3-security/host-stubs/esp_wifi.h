#pragma once
#include "nvs.h"
#include <cstdint>
enum wifi_mode_t { WIFI_MODE_NULL, WIFI_MODE_STA, WIFI_MODE_AP, WIFI_MODE_APSTA };
enum wifi_second_chan_t { WIFI_SECOND_CHAN_NONE };
esp_err_t esp_wifi_get_mode(wifi_mode_t*);
esp_err_t esp_wifi_get_channel(uint8_t*,wifi_second_chan_t*);
