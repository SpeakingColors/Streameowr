#!/bin/sh
# Builds and runs the core tests with sanitizers. No JUCE needed.
set -e
cd "$(dirname "$0")"
${CXX:-c++} -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined test_core.cpp -o /tmp/streameowr_core_tests
/tmp/streameowr_core_tests
