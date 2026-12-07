#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic \
    -DFM1_CARDPUTER_PRODUCTION=1 -Isrc \
    src/fw_file.cpp src/artifact.cpp src/fm1pkg_io.cpp \
    src/fm1pkg_profile_registry.cpp src/fm1pkg_profile_recognition.cpp \
    src/inspection_service.cpp tests/inspection_service_test.cpp \
    -o .pio/native-tests/inspection_service_production_test
.pio/native-tests/inspection_service_production_test