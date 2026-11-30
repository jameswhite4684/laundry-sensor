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

OtaRequest parseOtaCommand(
    const char* payload,
    size_t len)
{
    OtaRequest r;

    if (!payload || len == 0 || len > 512)
        return r;

    auto field = [&](const char* key,
                     char* dst,
                     size_t dstLen) -> bool
    {
        char pat[24];

        snprintf(
            pat,
            sizeof(pat),
            "\"%s\"",
            key);

        const char* p = strstr(payload, pat);

        if (!p)
            return false;

        p = strchr(
            p + strlen(pat),
            ':');

        if (!p)
            return false;

        p = strchr(p, '"');

        if (!p)
            return false;

        ++p;

        const char* end = strchr(p, '"');

        if (!end)
            return false;

        const size_t n =
            (size_t)(end - p);

        if (n == 0 || n >= dstLen)
            return false;

        memcpy(dst, p, n);

        dst[n] = 0;

        return true;
    };

    if (!field(
            "url",
            r.url,
            sizeof(r.url)))
        return r;

    if (!field(
            "md5",
            r.md5,
            sizeof(r.md5)))
        return r;

    field(
        "version",
        r.version,
        sizeof(r.version));

    const bool schemeOk =
        (strncmp(r.url, "http://", 7) == 0) ||
        (strncmp(r.url, "https://", 8) == 0);

    if (!schemeOk)
        return r;

    for (const char* c = r.url; *c; ++c)
    {
        if ((unsigned char)*c <= 0x20 ||
            (unsigned char)*c == 0x7f)
            return r;
    }

    if (strlen(r.md5) != 32)
        return r;

    r.valid = true;

    return r;
}

}  // namespace laundry
