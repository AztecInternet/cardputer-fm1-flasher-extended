#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/system_time.cpp src/hub_local_time.cpp src/backup_metadata.cpp src/ui_typography.cpp src/inspector_fonts.cpp \
    tests/hub_catalog_update_test.cpp -o .pio/native-tests/hub_catalog_update_test
.pio/native-tests/hub_catalog_update_test
