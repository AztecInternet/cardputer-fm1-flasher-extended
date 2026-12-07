#include "engine_identity.h"

namespace engine {

Unit classify_unit(uint16_t chip_key, uint32_t flash_id, bool calibration_reads_ok,
                   bool trimdat, bool trimcopy) {
    if (chip_key != 0x980F) return {MODEL_UNKNOWN, "unknown unit", "chip key is not 980F"};
    if (!calibration_reads_ok) return {MODEL_UNKNOWN, "unknown unit", "calibration evidence could not be read"};
    if (trimdat || trimcopy) return {MODEL_SMK37, "SMK-37", "its calibration record"};
    if (flash_id == 0xEB6014) return {MODEL_SMK37, "SMK-37", "flash ID"};
    if (flash_id == 0x856014 || flash_id == 0xB36014)
        return {MODEL_FM1, "FM-1", "flash ID, no SMK-37 data"};
    return {MODEL_UNKNOWN, "unknown unit", "flash ID not known"};
}

}  // namespace engine