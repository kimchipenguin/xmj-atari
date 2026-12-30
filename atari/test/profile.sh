#!/bin/sh
# Cycle profile of seed 1 on an 8 MHz ST, summed by function (VBL 2000-20000).
here=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
cd "$here"
m68k-atari-mint-gcc -std=gnu99 -O2 -fomit-frame-pointer -I. -Ibuild/gen -I../upstream -include fasttile.h \
    -o "$tmp/MJCORE.TTP" main.c server.c bot.c net.c netsys.c winrule.c ui_auto.c $EXTRA \
    ../upstream/tiles.c ../upstream/protocol.c \
    ../upstream/game.c ../upstream/scoring.c ../upstream/client.c -lm || exit 1
cd "$tmp"
printf 'b VBL = 2000 :once :trace :file on.ini\nb VBL = 20000 :once :trace :file off.ini\n' > start.ini
printf 'symbols prg\nprofile on\n' > on.ini
printf 'profile save saved.txt\nprofile cycles 30000\nquit\n' > off.ini
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy perl -e 'alarm 560; exec @ARGV' \
    hatari --tos "$HOME/Develop/emutos/etos256us.img" --machine st --cpulevel 0 \
    --cpuclock 8 --memsize 4 --sound off --mousewarp off --confirm-quit off \
    --fast-forward on --conout 2 --parse start.ini -d . \
    --auto 'C:\MJCORE.TTP -q 1' --run-vbls 21000 > out.log 2>&1
python3 -I "$here/test/sumprof.py" MJCORE.TTP saved.txt out.log
python3 -I "$here/test/callers.py" MJCORE.TTP saved.txt
cd /; rm -rf "$tmp"
