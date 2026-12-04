#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/inspection_presenter.cpp src/inspection_service.cpp src/artifact.cpp src/fw_file.cpp \
    src/fm1pkg_io.cpp src/fm1pkg_profile_registry.cpp src/fm1pkg_profile_recognition.cpp \
    tests/inspection_presenter_test.cpp -o .pio/native-tests/inspection_presenter_test
.pio/native-tests/inspection_presenter_test