#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/native-tests
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc \
    src/fm1pkg_profile_registry.cpp src/fm1_installation_evidence.cpp \
    tests/fm1_installation_evidence_test.cpp \
    -o .pio/native-tests/fm1_installation_evidence_test
.pio/native-tests/fm1_installation_evidence_test