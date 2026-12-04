#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/rescue_ui.cpp src/help_ui.cpp src/ui_typography.cpp src/inspector_fonts.cpp \
    tests/rescue_ui_test.cpp -o .pio/native-tests/rescue_ui_test
.pio/native-tests/rescue_ui_test