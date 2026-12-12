#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/hub_security.cpp tests/hub_security_test.cpp \
    -o .pio/native-tests/hub_security_test
.pio/native-tests/hub_security_test