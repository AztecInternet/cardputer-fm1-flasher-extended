#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tools
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc -Itools \
    src/fw_file.cpp src/fm1pkg_io.cpp src/fm1pkg_profile_registry.cpp src/fm1pkg_profile_recognition.cpp \
    src/fm1pkg_stream_builder.cpp \
    tools/fm1pkg.cpp tools/fm1pkg_import.cpp tools/fm1pkg_main.cpp \
    -o .pio/native-tools/fm1pkg
echo ".pio/native-tools/fm1pkg"