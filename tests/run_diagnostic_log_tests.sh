#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    tests/diagnostic_log_test.cpp -o .pio/native-tests/diagnostic_log_test
.pio/native-tests/diagnostic_log_test
