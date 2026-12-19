#include "universal_nvs.h"
#include <esp_partition.h>
#include <nvs_flash.h>
#ifdef ARDUINO_M5STACK_CARDPUTER
// Linker wrapping keeps Arduino initArduino() from opening or auto-erasing the
// outgoing application's default NVS before Launcher can snapshot it.
extern "C" esp_err_t __real_nvs_flash_init();
extern "C" esp_err_t __real_nvs_flash_erase();
extern "C" esp_err_t __wrap_nvs_flash_init() {
    if (launcherNvsIsolated()) return nvs_flash_init_partition("lnvs");
    return __real_nvs_flash_init();
}
extern "C" esp_err_t __wrap_nvs_flash_erase() {
    // Never let the Arduino bootstrap erase the application's NVS on an init error.
    if (launcherNvsIsolated()) return ESP_ERR_INVALID_STATE;
    return __real_nvs_flash_erase();
}
#endif
bool launcherNvsIsolated() {
#ifdef ARDUINO_M5STACK_CARDPUTER
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "lnvs") != nullptr;
#else
    return false;
#endif
}
const char *launcherNvsPartitionName() { return launcherNvsIsolated() ? "lnvs" : "nvs"; }
bool launcherNvsPrepareForRawApplicationWrite() {
    if (!launcherNvsIsolated()) return true; // Initial migration retains active old NVS at original address.
    const esp_err_t err = nvs_flash_deinit();
    return err == ESP_OK || err == ESP_ERR_NVS_NOT_INITIALIZED;
}
