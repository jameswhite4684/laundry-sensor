#include "ota.h"

namespace laundry {

const char* otaRunningSlot() {
    const esp_partition_t* p = esp_ota_get_running_partition();
    return p ? p->label : "?";
}

}  // namespace laundry
