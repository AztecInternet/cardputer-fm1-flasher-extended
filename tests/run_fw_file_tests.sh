#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/fw_file.cpp tests/fw_file_test.cpp -o .pio/native-tests/fw_file_test
.pio/native-tests/fw_file_test