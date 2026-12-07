#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/battery_policy.cpp tests/battery_policy_test.cpp \
    -o .pio/native-tests/battery_policy_test
.pio/native-tests/battery_policy_test