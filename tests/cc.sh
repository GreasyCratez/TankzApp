#!/bin/bash
cd "$(dirname "$0")/.."; mkdir -p build
"${SDK:-../../..}"/.sdk-tools/zigenv/Scripts/python.exe -m ziglang c++ -std=c++17 -O2 -Wall -Wextra -Isrc "$@"
