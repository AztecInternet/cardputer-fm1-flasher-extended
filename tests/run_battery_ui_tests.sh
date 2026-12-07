#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/battery_policy.cpp src/battery_ui.cpp tests/battery_ui_test.cpp \
    -o .pio/native-tests/battery_ui_test
.pio/native-tests/battery_ui_test