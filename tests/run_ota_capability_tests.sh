#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/ota_capability.cpp tests/ota_capability_test.cpp -o .pio/native-tests/ota_capability_test
.pio/native-tests/ota_capability_test