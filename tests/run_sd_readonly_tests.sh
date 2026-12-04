#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    tests/sd_readonly_test.cpp -o .pio/native-tests/sd_readonly_test
.pio/native-tests/sd_readonly_test