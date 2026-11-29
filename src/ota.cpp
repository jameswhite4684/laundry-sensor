#include "ota.h"

namespace laundry {

const char* otaRunningSlot() {
    const esp_partition_t* p = esp_ota_get_running_partition();
    return p ? p->label : "?";
}

bool otaPendingVerify() {
    const esp_partition_t* running =
        esp_ota_get_running_partition();

    esp_ota_img_states_t state;

    if (esp_ota_get_state_partition(running, &state) != ESP_OK)
        return false;

    return state == ESP_OTA_IMG_PENDING_VERIFY;
}

void otaConfirmHealthy() {
    const esp_partition_t* running =
        esp_ota_get_running_partition();

    esp_ota_img_states_t state;

    if (esp_ota_get_state_partition(running, &state) != ESP_OK)
        return;

    if (state != ESP_OTA_IMG_PENDING_VERIFY)
        return;

    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
        Serial.println(
            "[ota] new firmware confirmed healthy, rollback cancelled");
    } else {
        Serial.println(
            "[ota] WARNING: could not confirm image");
    }
}

void otaRollbackNow() {
    Serial.println("[ota] rolling back to previous firmware");
    Serial.flush();
    esp_ota_mark_app_invalid_rollback_and_reboot();
}

bool otaAlreadyApplied(
    Preferences& prefs,
    const char* version)
{
    if (!version || !version[0])
        return false;

    char seen[16] = {0};

    prefs.getBytes(
        "otaver",
        seen,
        sizeof(seen) - 1);

    return strncmp(
        seen,
        version,
        sizeof(seen) - 1) == 0;
}

void otaRecordApplied(
    Preferences& prefs,
    const char* version)
{
    if (version && version[0]) {
        prefs.putBytes(
            "otaver",
            version,
            strnlen(version, 15) + 1);
    }
}

}  // namespace laundry
