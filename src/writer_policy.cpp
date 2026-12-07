#include "writer.h"

namespace writer {

bool sector_is_writable(const Source &src, uint32_t address) {
    if (address % SECTOR != 0 || address < src.lo || address >= src.hi || address >= END) return false;
    if (src.keep_hi > src.keep_lo && address >= src.keep_lo && address < src.keep_hi) return false;
    return true;
}

bool preserves_bootloader(const Source &src) { return src.lo >= BOOT_AREA; }

}  // namespace writer