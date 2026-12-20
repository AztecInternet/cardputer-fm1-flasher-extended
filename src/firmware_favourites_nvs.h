#pragma once

#include <Preferences.h>
#include <stdio.h>

#include "firmware_favourites.h"

namespace firmware_favourites {

// Separate from SD files and all installation state. One NVS blob per favourite.
class NvsBackend {
public:
    bool begin() { return preferences_.begin("fm1fav", false); }

    ReadResult read(uint8_t slot, Record *record) {
        char key[8];
        make_key(slot, key);
        if (!preferences_.isKey(key)) return MISSING;
        if (preferences_.getBytesLength(key) != sizeof *record) return READ_ERROR;
        return preferences_.getBytes(key, record, sizeof *record) == sizeof *record
                   ? PRESENT : READ_ERROR;
    }

    bool write(uint8_t slot, const Record &record) {
        char key[8];
        make_key(slot, key);
        return preferences_.putBytes(key, &record, sizeof record) == sizeof record;
    }

    bool erase(uint8_t slot) {
        char key[8];
        make_key(slot, key);
        return preferences_.remove(key);
    }

private:
    static void make_key(uint8_t slot, char (&key)[8]) {
        snprintf(key, sizeof key, "fav%02u", static_cast<unsigned>(slot));
    }

    Preferences preferences_;
};

}  // namespace firmware_favourites
