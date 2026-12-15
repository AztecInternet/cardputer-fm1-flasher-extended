#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hub_release {

// Limit release metadata without allocating a response-sized buffer. The
// reader returns a byte (0..255), -1 at complete EOF, or -2 on transport error.
static constexpr size_t RESPONSE_LIMIT = 64 * 1024;
using ReadByte = int (*)(void *context);

enum Result : uint8_t { FOUND, NO_MATCH, AMBIGUOUS, INVALID_RESPONSE };

bool valid_tag(const char *tag);
bool api_url(const char *repository, const char *tag, char *url, size_t capacity);
Result resolve(ReadByte read, void *context, const char *tag, uint32_t size,
               const char *sha256, uint64_t *asset_id);

}  // namespace hub_release
