#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/fw_file.cpp src/artifact.cpp tests/artifact_test.cpp \
    -o .pio/native-tests/artifact_test
.pio/native-tests/artifact_test