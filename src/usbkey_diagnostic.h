#pragma once

namespace engine {
// Advanced USB Key only. Save after the connection attempt, never during it.
void usbkey_diagnostic_begin();
bool usbkey_diagnostic_save(const char *outcome);
}
