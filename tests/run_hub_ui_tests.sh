#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/contextual_ui.cpp src/hub_ui.cpp src/help_ui.cpp src/home_ui.cpp src/advanced_ui.cpp src/search_ui.cpp src/wifi_ui.cpp \
    src/ui_typography.cpp src/inspector_fonts.cpp \
    tests/hub_ui_test.cpp -o .pio/native-tests/hub_ui_test
.pio/native-tests/hub_ui_test