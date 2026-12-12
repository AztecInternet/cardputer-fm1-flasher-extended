#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/backup_metadata.cpp src/system_time.cpp tests/system_time_test.cpp \
    -o .pio/native-tests/system_time_test
.pio/native-tests/system_time_test