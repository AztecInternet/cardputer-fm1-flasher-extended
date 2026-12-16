#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/sd_firmware_browser_ui.cpp tests/sd_readonly_test.cpp -o .pio/native-tests/sd_readonly_test
.pio/native-tests/sd_readonly_test