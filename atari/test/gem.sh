#!/bin/sh
# gem.sh st-mono|falcon OUTDIR SCRIPT: run the GEM game in Hatari without
# window or sound and feed it a key script.  Script lines: "key K",
# "ctrl K", "alt K", "wait S", "shot NAME".  The drive is OUTDIR/drive.
here=$(cd "$(dirname "$0")/.." && pwd)
m=$1; out=$2; script=$3
mkdir -p "$out/drive"
case $m in
st104) cp "$here/MAHJONG.APP" "$out/drive/MAHJONG.APP"
         set -- --tos "$HOME/Documents/ST/TOS v1.04 (1989)(Atari Corp)(Mega ST)(DE)[Rainbow TOS].img" --machine megast --monitor mono ;;
vdi) cp "$here/MAHJONG.APP" "$out/drive/MAHJONG.APP"
         set -- --tos "$HOME/Develop/atari-mint-sdl/etos512us.img" --machine megaste --vdi on --vdi-planes ${PLANES:-1} --vdi-width ${VW:-1024} --vdi-height ${VH:-768} ;;
tt) cp "$here/MAHJNG_F.APP" "$out/drive/MAHJONG.APP"
         set -- --tos "$HOME/Develop/atari-mint-sdl/etos512us.img" --machine tt --monitor mono --fpu 68882 ;;
st-mono) cp "$here/MAHJONG.APP" "$out/drive/MAHJONG.APP"
         set -- --tos "$HOME/Develop/emutos/etos256us.img" --machine st --monitor mono ;;
falcon)  cp "$here/MAHJNG_F.APP" "$out/drive/MAHJONG.APP"
         set -- --tos "$HOME/Develop/atari-mint-sdl/etos512us.img" --machine falcon \
             --dsp none --monitor vga --fpu 68882 ;;
esac
cp "$here/MAHJONG.RSC" "$out/drive/"
rm -f "$out/fifo"
mkdir -p "$out/home"   # leave the user's Hatari settings and NVRAM alone
HOME="$out/home" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy hatari "$@" --memsize 4 --sound off \
    --mousewarp off --confirm-quit off --statusbar off --borders off \
    --fast-forward on --cmd-fifo "$out/fifo" -d "$out/drive" \
    --auto 'C:\MAHJONG.APP' > "$out/hatari.log" 2>&1 &
pid=$!
sleep 9
send() { echo "$1" > "$out/fifo"; sleep 0.4; }
while read -r cmd arg; do
    case $cmd in
    key)  send "hatari-event keypress $arg" ;;
    ctrl) send "hatari-event keydown 0x1d"; send "hatari-event keypress $arg"
          send "hatari-event keyup 0x1d" ;;
    alt)  send "hatari-event keydown 0x38"; send "hatari-event keypress $arg"
          send "hatari-event keyup 0x38" ;;
    wait) sleep "$arg" ;;
    shot) send "hatari-debug screenshot $out/$arg.png"; sleep 0.6 ;;
    esac
done < "$script"
kill $pid
