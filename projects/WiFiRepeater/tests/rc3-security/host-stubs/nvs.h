#pragma once
#include <cstddef>
typedef int nvs_handle_t;
typedef int esp_err_t;
enum nvs_open_mode_t { NVS_READONLY, NVS_READWRITE };
enum : int {ESP_OK=0, ESP_ERR_NVS_NOT_FOUND=1, ESP_ERR_NVS_INVALID_LENGTH=2, ESP_FAIL=3};
esp_err_t nvs_open(const char*,nvs_open_mode_t,nvs_handle_t*);
esp_err_t nvs_get_str(nvs_handle_t,const char*,char*,std::size_t*);
esp_err_t nvs_set_str(nvs_handle_t,const char*,const char*);
esp_err_t nvs_commit(nvs_handle_t);
void nvs_close(nvs_handle_t);
