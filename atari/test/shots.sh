#!/bin/sh
# shots.sh st-mono|falcon: run the GEM game in Hatari without window or sound,
# play it with keys (cursor left, Return, P) and save screenshots to
# build/shots.
here=$(cd "$(dirname "$0")/.." && pwd)
m=${1:-st-mono}
tmp=$(mktemp -d)
mkdir -p "$here/build/shots"
case $m in
st-mono) cp "$here/MAHJONG.APP" "$tmp/MAHJONG.APP"; cp "$here/MAHJONG.RSC" "$tmp/"
         set -- --tos "$HOME/Develop/emutos/etos256us.img" --machine st --monitor mono ;;
falcon)  cp "$here/MAHJNG_F.APP" "$tmp/MAHJONG.APP"; cp "$here/MAHJONG.RSC" "$tmp/"
         set -- --tos "$HOME/Develop/atari-mint-sdl/etos512us.img" --machine falcon \
             --dsp none --monitor vga --fpu 68882 ;;
esac
cd "$tmp" || exit 1
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy hatari "$@" --memsize 4 --sound off \
    --mousewarp off --confirm-quit off --statusbar off --borders off \
    --fast-forward on --cmd-fifo "$tmp/fifo" -d . --auto 'C:\MAHJONG.APP' \
    > out.log 2>&1 &
pid=$!
sleep 8
n=0
for shot in 1 2 3 4; do
    while [ $n -lt $((shot * ${STEPS:-25})) ]; do
        for k in 0x4b 0x1c p; do
            echo "hatari-event keypress $k" > "$tmp/fifo"
            sleep 0.3
        done
        n=$((n + 1))
    done
    echo "hatari-debug screenshot $here/build/shots/$m-key$shot.png" > "$tmp/fifo"
    sleep 1
done
kill $pid
ls "$here/build/shots" | grep "^$m-key"
