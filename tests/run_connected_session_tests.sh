#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/connected_session.cpp src/connected_device_ui.cpp src/contextual_ui.cpp \
    src/help_ui.cpp src/ui_typography.cpp \
    tests/connected_session_test.cpp -o .pio/native-tests/connected_session_test
.pio/native-tests/connected_session_test