#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/hub_catalog.cpp src/hub_security.cpp src/hub_release.cpp tests/hub_catalog_test.cpp \
    -o .pio/native-tests/hub_catalog_test
.pio/native-tests/hub_catalog_test