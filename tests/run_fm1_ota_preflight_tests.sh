#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/fw_file.cpp src/fm1pkg_io.cpp src/fm1_fwsc_package.cpp \
    src/official_legacy_ota.cpp src/official_legacy_ota_hardware.cpp \
    src/fm1_ota_preflight.cpp tests/fm1_ota_preflight_test.cpp \
    -o .pio/native-tests/fm1_ota_preflight_test
.pio/native-tests/fm1_ota_preflight_test