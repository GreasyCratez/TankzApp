#!/bin/bash
# the test player under the memory checkers, four campaigns at once (Linux or WSL).   bash tests/rules.sh [seeds]
cd "$(dirname "$0")/.."; T=$(mktemp -d); g++ -std=c++17 -O1 -g -D_GLIBCXX_ASSERTIONS -fsanitize=address,undefined -Wall tests/play.cpp -o $T/play || exit 1
for s in ${*:-1 2 3 4}; do (timeout 110 $T/play $s > $T/$s.txt 2>&1; echo "seed $s: code $?" >> $T/$s.txt) & done
wait; grep -h -A12 -E 'runtime error|ERROR|Assert' $T/*.txt | head -40; tail -qn2 $T/*.txt; rm -r $T
