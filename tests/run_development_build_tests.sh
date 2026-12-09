#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    tests/development_build_test.cpp -o .pio/native-tests/development_build_test
.pio/native-tests/development_build_test