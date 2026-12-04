#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/contextual_ui.cpp src/firmware_source_ui.cpp src/home_ui.cpp src/sd_firmware_browser_ui.cpp \
    src/ui_typography.cpp src/inspector_fonts.cpp tests/home_ui_test.cpp \
    -o .pio/native-tests/home_ui_test
.pio/native-tests/home_ui_test