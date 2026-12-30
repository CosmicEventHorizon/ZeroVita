#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p build/host-tests
"${CXX:-c++}" -std=c++11 -pthread -I tests/relay/include \
    src/relay.cpp tests/relay/main.cpp -o build/host-tests/relay
ulimit -c 0
build/host-tests/relay
