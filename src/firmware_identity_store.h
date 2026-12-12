#pragma once

#include "firmware_identity.h"

namespace firmware_identity_store {

size_t load(firmware_identity::LearnedRecord *records, size_t capacity);
bool remember(const firmware_identity::LearnedRecord &record);
firmware_identity::LearnedRecord *workspace();

}  // namespace firmware_identity_store