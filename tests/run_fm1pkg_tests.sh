#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc -Itools \
    src/fw_file.cpp src/fm1pkg_io.cpp src/fm1pkg_profile_registry.cpp src/fm1pkg_profile_recognition.cpp \
    src/fm1pkg_stream_builder.cpp \
    src/fm1pkg_cardputer_linkage.cpp \
    tools/fm1pkg.cpp tools/fm1pkg_import.cpp tests/fm1pkg_test.cpp \
    -o .pio/native-tests/fm1pkg_test
.pio/native-tests/fm1pkg_test