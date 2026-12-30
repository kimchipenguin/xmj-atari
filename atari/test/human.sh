#!/bin/sh
# 200 whole games with seat 0 answering at random: none may stall or draw an
# error from the server.
cd "$(dirname "$0")/.."
bad=0
for s in $(seq 1 200); do
    out=$(./build/mjcore -a $s 2>&1)
    if ! echo "$out" | grep -q '^Game over (human' || echo "$out" | grep -q '^error\|stalled'; then
        bad=$((bad+1)); echo "seed $s: $(echo "$out" | grep -m2 '^error\|stalled' | tr '\n' ' ')"
    fi
done
echo failures=$bad
