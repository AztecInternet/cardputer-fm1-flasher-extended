#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/fw_file.cpp src/fm1pkg_io.cpp src/fm1pkg_profile_registry.cpp \
    src/fm1pkg_profile_recognition.cpp src/fm1pkg_writer_source.cpp \
    tests/fm1pkg_writer_source_test.cpp \
    -o .pio/native-tests/fm1pkg_writer_source_test
.pio/native-tests/fm1pkg_writer_source_test