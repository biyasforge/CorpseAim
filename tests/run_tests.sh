#!/bin/bash
# Builds and runs the core unit tests on a desktop host (Linux/macOS). Usage: bash tests/run_tests.sh [doctest args]
set -e
cd "$(dirname "$0")/.."
CXX="${CXX:-g++}"
mkdir -p build/tests
$CXX -std=c++23 -O0 -g -Wall -Wextra -Icore -Itests core/*.cpp tests/*.cpp -o build/tests/ca_tests
./build/tests/ca_tests "$@"
