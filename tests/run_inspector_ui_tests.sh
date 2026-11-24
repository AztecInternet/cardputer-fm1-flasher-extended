#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/inspector_ui.cpp src/ui_typography.cpp src/inspector_fonts.cpp tests/inspector_ui_test.cpp \
    -o .pio/native-tests/inspector_ui_test
.pio/native-tests/inspector_ui_test