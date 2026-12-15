#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/hub_release.cpp src/hub_security.cpp tests/hub_release_test.cpp \
    -o .pio/native-tests/hub_release_test
.pio/native-tests/hub_release_test
