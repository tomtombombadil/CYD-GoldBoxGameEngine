#!/bin/bash
# The decoders' fuzzer (tools/devkit/fuzz/fuzz_decoders.cpp) under ASan + UBSan: build.sh [out dir]
set -e
R=$(cd "$(dirname "$0")/../../.." && pwd)
O=${1:-/tmp/claude-0/fuzz}; mkdir -p "$O"
g++ -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -I"$R/src" -o "$O/fuzz_decoders" "$R/tools/devkit/fuzz/fuzz_decoders.cpp" "$R"/src/engine/*.cpp
echo "built $O/fuzz_decoders"
