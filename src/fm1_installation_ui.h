#pragma once

namespace fm1_installation_ui {

// Runs the end-to-end generic request-driven OTA installer workflow.
void run();
void run_from_home();

// Runs the same workflow for an already selected FWSC path, such as a package
// downloaded by Firmware Hub or selected by the shared SD firmware browser.
void run_path(const char *path);

}  // namespace fm1_installation_ui