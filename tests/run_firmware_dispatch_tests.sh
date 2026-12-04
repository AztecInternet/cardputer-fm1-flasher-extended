#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    tests/firmware_dispatch_test.cpp -o .pio/native-tests/firmware_dispatch_test
.pio/native-tests/firmware_dispatch_test