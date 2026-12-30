#!/bin/sh
# Play seeds 1-200 and compare with the games of the unmodified bot
# (build/ref, made by running the previous build the same way).
cd "$(dirname "$0")"
d=0
for s in $(seq 1 200); do
    grep -v '^GameOver' build/ref/$s.log > build/cmp.tmp
    ./build/mjcore $s 2>/dev/null | grep -v '^==\|^GameOver' | cmp -s - build/cmp.tmp || d=$((d+1))
done
echo differing=$d
