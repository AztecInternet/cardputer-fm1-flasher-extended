#pragma once

namespace fm1_installation_ui {

enum Source {
    SOURCE_SD_CARD = 0,
    SOURCE_FIRMWARE_HUB,
};

// Runs the end-to-end generic request-driven OTA installer workflow.
void run();
void run_from_home(const char *preferred_path = nullptr);

// Runs the same workflow for an already selected FWSC path, such as a package
// downloaded by Firmware Hub or selected by the shared SD firmware browser.
void run_path(const char *path);
void run_path(const char *path, Source source);

}  // namespace fm1_installation_ui