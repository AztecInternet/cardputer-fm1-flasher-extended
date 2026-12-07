#pragma once

#include <stdint.h>

#include "installation_log.h"

namespace installation_log_sd {

static constexpr const char *DIRECTORY = "/fm1/install-logs";
static constexpr uint8_t MAX_ENTRIES = installation_log::RETAINED_ATTEMPTS;

struct Entry {
    uint32_t identifier = 0;
    uint32_t size = 0;
    char name[installation_log::MAX_FILENAME] = {};
    char path[installation_log::MAX_PATH] = {};
};

struct Catalog {
    Entry entries[MAX_ENTRIES] = {};
    uint8_t count = 0;
};

bool begin_attempt(installation_log::Recorder *recorder, uint32_t started_ms,
                   const installation_log::Metadata &metadata);
bool scan(Catalog *catalog);

}  // namespace installation_log_sd