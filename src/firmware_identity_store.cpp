#include "firmware_identity_store.h"

#include <Arduino.h>
#include <SD.h>
#include <string.h>

#include "sdcard.h"

namespace firmware_identity_store {
namespace {

static constexpr const char *PATH = "/fm1/firmware-identities.dat";
static constexpr const char *TEMP_PATH = "/fm1/firmware-identities.tmp";
static constexpr uint32_t MAGIC = 0x31444946;  // FID1
static firmware_identity::LearnedRecord records_workspace[firmware_identity::MAX_RECORDS];

struct Header {
    uint32_t magic;
    uint16_t version;
    uint16_t count;
};

bool read_all(firmware_identity::LearnedRecord *records, size_t capacity, size_t *count) {
    *count = 0;
    if (!sd_ready() || !SD.exists(PATH)) return true;
    File file = SD.open(PATH, FILE_READ);
    Header header{};
    if (!file || file.read(reinterpret_cast<uint8_t *>(&header), sizeof header) != sizeof header ||
        header.magic != MAGIC || header.version != 1 ||
        header.count > firmware_identity::MAX_RECORDS) {
        if (file) file.close();
        return false;
    }
    const size_t wanted = header.count < capacity ? header.count : capacity;
    for (size_t i = 0; i < wanted; ++i) {
        if (file.read(reinterpret_cast<uint8_t *>(&records[i]), sizeof records[i]) !=
            sizeof records[i]) {
            file.close();
            return false;
        }
    }
    file.close();
    *count = wanted;
    return true;
}

}  // namespace

firmware_identity::LearnedRecord *workspace() { return records_workspace; }

size_t load(firmware_identity::LearnedRecord *records, size_t capacity) {
    if (!records || !capacity) return 0;
    size_t count = 0;
    return read_all(records, capacity, &count) ? count : 0;
}

bool remember(const firmware_identity::LearnedRecord &record) {
    if (!sd_ready()) return false;
    firmware_identity::LearnedRecord *records = workspace();
    size_t count = 0;
    if (!read_all(records, firmware_identity::MAX_RECORDS, &count)) return false;
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(records[i].raw_identity, record.raw_identity) == 0 &&
            records[i].build_hash_valid == record.build_hash_valid &&
            (!record.build_hash_valid ||
             memcmp(records[i].build_hash, record.build_hash, sizeof record.build_hash) == 0) &&
            firmware_identity::same_description(records[i], record)) return true;
    }
    if (count >= firmware_identity::MAX_RECORDS) return false;
    records[count++] = record;
    if (!SD.exists("/fm1") && !SD.mkdir("/fm1")) return false;
    if (SD.exists(TEMP_PATH)) SD.remove(TEMP_PATH);
    File file = SD.open(TEMP_PATH, FILE_WRITE);
    if (!file) return false;
    Header header{MAGIC, 1, static_cast<uint16_t>(count)};
    bool ok = file.write(reinterpret_cast<const uint8_t *>(&header), sizeof header) == sizeof header;
    for (size_t i = 0; ok && i < count; ++i)
        ok = file.write(reinterpret_cast<const uint8_t *>(&records[i]), sizeof records[i]) ==
             sizeof records[i];
    file.close();
    if (!ok) {
        SD.remove(TEMP_PATH);
        return false;
    }
    if (SD.exists(PATH) && !SD.remove(PATH)) {
        SD.remove(TEMP_PATH);
        return false;
    }
    if (!SD.rename(TEMP_PATH, PATH)) {
        SD.remove(TEMP_PATH);
        return false;
    }
    return true;
}

}  // namespace firmware_identity_store