#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/contextual_ui.cpp src/connected_device_ui.cpp src/help_ui.cpp \
    src/installation_log_viewer.cpp \
    src/ui_typography.cpp src/inspector_fonts.cpp \
    tests/connected_device_ui_test.cpp -o .pio/native-tests/connected_device_ui_test
.pio/native-tests/connected_device_ui_test