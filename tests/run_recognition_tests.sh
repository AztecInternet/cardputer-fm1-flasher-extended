#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/fw_file.cpp src/artifact.cpp src/recognition.cpp tests/recognition_test.cpp \
    -o .pio/native-tests/recognition_test
.pio/native-tests/recognition_test