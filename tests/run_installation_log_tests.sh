#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/installation_log.cpp tests/installation_log_test.cpp \
    -o .pio/native-tests/installation_log_test
.pio/native-tests/installation_log_test
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/installation_log_viewer.cpp src/ui_typography.cpp src/inspector_fonts.cpp \
    tests/installation_log_viewer_test.cpp \
    -o .pio/native-tests/installation_log_viewer_test
.pio/native-tests/installation_log_viewer_test