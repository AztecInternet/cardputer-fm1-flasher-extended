#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/backup_metadata.cpp tests/backup_metadata_test.cpp \
    -o .pio/native-tests/backup_metadata_test
.pio/native-tests/backup_metadata_test