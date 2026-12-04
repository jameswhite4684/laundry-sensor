#pragma once
#include <esp_err.h>
#include <stddef.h>
#include <stdint.h>
typedef enum { ESP_PARTITION_TYPE_APP = 0, ESP_PARTITION_TYPE_DATA = 1 }
    esp_partition_type_t;
typedef enum { ESP_PARTITION_SUBTYPE_ANY = 0xff,
               ESP_PARTITION_SUBTYPE_DATA_NVS = 2,
               ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 0x82 }
    esp_partition_subtype_t;
struct esp_partition_t {
  esp_partition_type_t type;
  esp_partition_subtype_t subtype;
  uint32_t address;
  uint32_t size;
  char label[17];
  bool encrypted;
};
typedef void* esp_partition_iterator_t;
const esp_partition_t* esp_partition_find_first(esp_partition_type_t,
                                                esp_partition_subtype_t,
                                                const char*);
esp_err_t esp_partition_read(const esp_partition_t*, size_t, void*, size_t);
esp_err_t esp_partition_write(const esp_partition_t*, size_t, const void*, size_t);
esp_err_t esp_partition_erase_range(const esp_partition_t*, size_t, size_t);
void resetFakeEspPartition();
