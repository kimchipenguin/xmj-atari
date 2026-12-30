#!/bin/sh
# bench.sh st|falcon|falconfpu [program]: play seed 1 in Hatari without
# window or sound and print the time and discard count after each hand.
here=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
m=${1:-st}
prg=${2:-$here/MJCORE.TTP}
cp "$prg" "$tmp/MJCORE.TTP"
rom=$HOME/Develop/atari-mint-sdl/etos512us.img
case $m in
st)        set -- --tos "$HOME/Develop/emutos/etos256us.img" --machine st --cpulevel 0 --cpuclock 8 ;;
falcon)    set -- --tos "$rom" --machine falcon --dsp none --cpu-exact on ;;
falconfpu) set -- --tos "$rom" --machine falcon --dsp none --cpu-exact on --fpu 68882 ;;
esac
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy perl -e 'alarm 560; exec @ARGV' \
    hatari "$@" --memsize 4 --sound off --mousewarp off --confirm-quit off \
    --fast-forward on --conout 2 -d "$tmp" --auto 'C:\MJCORE.TTP -q 1' \
    --run-vbls ${VBLS:-40000} > "$tmp/out.log" 2>/dev/null
grep '^==' "$tmp/out.log" | head -${HANDS:-8}
rm -rf "$tmp"
