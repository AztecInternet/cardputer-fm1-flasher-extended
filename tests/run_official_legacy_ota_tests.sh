#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/fw_file.cpp src/fm1pkg_io.cpp src/fm1_fwsc_package.cpp src/official_legacy_ota.cpp \
    src/official_legacy_ota_transport.cpp src/official_legacy_ota_hardware.cpp \
    tests/official_legacy_ota_test.cpp \
    -o .pio/native-tests/official_legacy_ota_test
.pio/native-tests/official_legacy_ota_test

${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    -DFM1_ENABLE_PHYSICAL_OTA=1 -DARDUINO_ARCH_ESP32=1 \
    src/official_legacy_ota_hardware.cpp \
    tests/official_legacy_ota_hardware_enabled_test.cpp \
    -o .pio/native-tests/official_legacy_ota_hardware_enabled_test
.pio/native-tests/official_legacy_ota_hardware_enabled_test