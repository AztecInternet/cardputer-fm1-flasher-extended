#pragma once

namespace fm1_installation_ui {

// Runs the end-to-end installer workflow. The production hardware entry point
// remains unconditionally locked, so no firmware-bearing command is reachable.
void run();

}  // namespace fm1_installation_ui