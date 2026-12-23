#include "diagnostic_log.h"

#include "development_build.h"
#include "sdcard.h"

#ifndef APP_VERSION
#define APP_VERSION "not available"
#endif

namespace diagnostic_log {
namespace {

struct SdStorage {
    File open_append(const char *path) { return SD.open(path, FILE_APPEND); }
    bool exists(const char *path) { return SD.exists(path); }
    bool remove_file(const char *path) {
        File file = SD.open(path, FILE_READ);
        if (!file || file.isDirectory()) {
            if (file) file.close();
            return false;
        }
        file.close();
        return SD.remove(path);
    }
    bool rename_file(const char *from, const char *to) { return SD.rename(from, to); }
};

static constexpr char ROTATION_HEADER[] =
    "\n--- log rotated, synth rescue " APP_VERSION
    ", development " FM1_DEVELOPMENT_BUILD_IDENTIFIER "\n";

}  // namespace

bool append_record(const char *text, size_t length) {
    if (!sd_ok) return false;
    SdStorage storage;
    return append(storage, text, length, ROTATION_HEADER, sizeof ROTATION_HEADER - 1);
}

}  // namespace diagnostic_log
