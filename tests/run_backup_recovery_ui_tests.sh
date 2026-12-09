#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/contextual_ui.cpp src/backup_recovery_ui.cpp \
    src/ui_typography.cpp src/inspector_fonts.cpp \
    tests/backup_recovery_ui_test.cpp -o .pio/native-tests/backup_recovery_ui_test
.pio/native-tests/backup_recovery_ui_test