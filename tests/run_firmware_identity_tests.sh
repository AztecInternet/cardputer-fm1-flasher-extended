#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/firmware_identity.cpp tests/firmware_identity_test.cpp \
    -o .pio/native-tests/firmware_identity_test
.pio/native-tests/firmware_identity_test