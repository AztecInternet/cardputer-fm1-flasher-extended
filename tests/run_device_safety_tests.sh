#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/engine_identity.cpp src/writer_policy.cpp tests/device_safety_test.cpp \
    -o .pio/native-tests/device_safety_test
.pio/native-tests/device_safety_test