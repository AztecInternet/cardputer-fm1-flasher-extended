#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/inspector_ui.cpp src/sd_firmware_browser_ui.cpp src/inspection_presenter.cpp src/inspection_service.cpp src/artifact.cpp src/fw_file.cpp \
    src/fm1pkg_io.cpp src/fm1pkg_profile_registry.cpp src/fm1pkg_profile_recognition.cpp \
    src/ui_typography.cpp src/inspector_fonts.cpp src/hub_ui.cpp tests/inspector_ui_test.cpp \
    -o .pio/native-tests/inspector_ui_test
.pio/native-tests/inspector_ui_test