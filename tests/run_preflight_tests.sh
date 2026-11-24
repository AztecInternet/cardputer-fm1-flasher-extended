#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/recipe.cpp src/preflight.cpp tests/preflight_test.cpp \
    -o .pio/native-tests/preflight_test
.pio/native-tests/preflight_test