#pragma once

#include <stdint.h>
#include "ui_keys.h"

namespace ui_key {

// Only the physical vertical arrows (including their one-handed punctuation
// forms) repeat. Letter shortcuts have different meanings on different screens.
constexpr bool repeatable(int key) {
    return key == UP || key == DOWN || key == ';' || key == '.';
}

class Repeat {
public:
    static constexpr uint32_t INITIAL_MS = 500;
    static constexpr uint32_t INTERVAL_MS = 100;

    void reset() { key_ = 0; }

    // The caller delivers ordinary key edges separately. A repeat is armed
    // only by a fresh eligible edge, never by a key held on screen entry.
    // A slow frame produces at most one event, with no catch-up burst.
    int poll(int held, bool edge, uint32_t now) {
        if (!repeatable(held)) { reset(); return 0; }
        if (edge) {
            key_ = held;
            last_ = now;
            interval_ = INITIAL_MS;
            return 0;
        }
        if (held != key_) { reset(); return 0; }
        if (now - last_ < interval_) return 0;
        last_ = now;
        interval_ = INTERVAL_MS;
        return key_;
    }

private:
    int key_ = 0;
    uint32_t last_ = 0;
    uint32_t interval_ = INITIAL_MS;
};

}  // namespace ui_key
