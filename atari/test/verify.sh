#!/bin/sh
# verify.sh program: play with keys in Hatari and, at several points, take a
# screenshot before and after a forced full repaint ("f", test builds only).
here=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
out=$here/build/verify
mkdir -p "$out"
cp "$1" "$tmp/MAHJONG.APP"
cd "$tmp" || exit 1
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy hatari \
    --tos "$HOME/Develop/atari-mint-sdl/etos512us.img" --machine falcon --dsp none \
    --monitor vga --fpu 68882 --memsize 4 --sound off --mousewarp off \
    --confirm-quit off --statusbar off --borders off --fast-forward on \
    --cmd-fifo "$tmp/fifo" -d . --auto 'C:\MAHJONG.APP' > out.log 2>&1 &
pid=$!
sleep 8
send() { echo "$1" > "$tmp/fifo"; sleep "${2:-0.3}"; }
for point in 1 2 3 4 5 6 7 8; do
    n=0
    while [ $n -lt $((point * 2 + 3)) ]; do
        for k in 0x4b 0x1c p; do send "hatari-event keypress $k"; done
        n=$((n + 1))
    done
    sleep 3
    send "hatari-debug screenshot $out/$point-a.png" 1
    send "hatari-event keypress f" 2
    send "hatari-debug screenshot $out/$point-b.png" 1
done
kill $pid
cp "$tmp/draw.log" "$out/draw.log"
for point in 1 2 3 4 5 6 7 8; do
    if cmp -s "$out/$point-a.png" "$out/$point-b.png"; then echo "$point same"
    else echo "$point DIFFERENT"; fi
done
grep '^full' "$out/draw.log" | tr '\n' ' '; echo
awk '!/^full/ {u++; d+=$1; t+=$2} END {printf "%d updates, %.1f tiles painted each, %.1f on the table\n", u, d/u, t/u}' "$out/draw.log"
