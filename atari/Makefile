# XMJ core for the Atari.  "make" builds MJCORE.TTP, "make host" the same
# program for the build machine.  The upstream sources are not modified.
UP     = ../upstream
CROSS  = m68k-atari-mint-gcc
CFLAGS = -std=gnu99 -O2 -fomit-frame-pointer
INC    = -I. -Ibuild/gen -I$(UP) -include fasttile.h

SRCS = main.c server.c bot.c net.c netsys.c winrule.c ui_auto.c $(addprefix $(UP)/,\
       tiles.c protocol.c game.c scoring.c client.c)
GEN  = build/gen/.done
HDRS = game.h player.h protocol.h tiles.h

all: MJCORE.TTP gem

# The GEM game: the core with ui_gem.c instead of main.c and ui_auto.c,
# for 68000, 68020-60 with FPU and ColdFire (FireBee).  CF-Lib and GEMlib
# have to be in the compiler's sysroot.  "New game" needs the link order
# gd_first, the game, gd_last (see reset.c).
GAME = gd_first.c server.c bot.c net.c netsys.c winrule.c $(addprefix $(UP)/,\
       tiles.c protocol.c game.c scoring.c client.c) gd_last.c
GEM  = ui_gem.c gemdlg.c reset.c aesfix.c font.c
CPU_68k = -m68000
CPU_020 = -m68020-60
CPU_v4e = -mcpu=5475
APP_68k = MAHJONG.APP
APP_020 = MAHJNG_F.APP
APP_v4e = MAHJNG_V.APP
APPS = $(APP_68k) $(APP_020) $(APP_v4e)
GEMDEPS = $(GEM) $(GAME) core.h human.h gemdlg.h reset.h mj_rsc.h font.h font_art.h greedy.c \
          memo.h fasttile.h tiles_art.h $(GEN) MAHJONG.RSC

define APP_RULE
$$(APP_$(1)): $$(GEMDEPS)
	@mkdir -p build/$(1)
	for f in $$(GEM) $$(GAME); do $$(CROSS) $$(CFLAGS) $$(CPU_$(1)) $$(INC) \
	  -c $$$$f -o build/$(1)/$$$$(basename $$$$f .c).o || exit 1; done
	$$(CROSS) $$(CPU_$(1)) -Wl,--wrap=mt_wind_create_grect -o $$@ \
	  $$(addprefix build/$(1)/,$$(notdir $$(GEM:.c=.o) $$(GAME:.c=.o))) \
	  -lcflib -lgem -lm
	$$(subst gcc,strip,$$(CROSS)) $$@
endef
$(foreach c,68k 020 v4e,$(eval $(call APP_RULE,$(c))))

gem: $(APPS)

MAHJONG.RSC mj_rsc.h: tools/mkrsc.py
	python3 -I tools/mkrsc.py MAHJONG.RSC mj_rsc.h

dist: gem
	mkdir -p ../dist
	cp -f $(APPS) MAHJONG.RSC ../README.TXT $(UP)/LICENCE ../dist/
	cp -f fonts/OFL.txt ../dist/FONTOFL.TXT


tiles_art.h: tools/mktiles.py
	python3 tools/mktiles.py $(UP)/tiles-v1 $@
host: build/mjcore

$(GEN): $(addprefix $(UP)/,$(HDRS) make-enums.pl proto-encode-msg.pl proto-decode-msg.pl)
	mkdir -p build/gen
	cd build/gen && for h in $(HDRS); do cp ../../$(UP)/$$h . && \
	  perl ../../$(UP)/make-enums.pl $$h || exit 1; done
	cd build/gen && for m in -cmsg -pmsg; do \
	  perl ../../$(UP)/proto-encode-msg.pl $$m && \
	  perl ../../$(UP)/proto-decode-msg.pl $$m || exit 1; done
	cd build/gen && rm $(HDRS)
	touch $@

MJCORE.TTP: $(SRCS) core.h human.h greedy.c memo.h fasttile.h $(GEN)
	$(CROSS) $(CFLAGS) $(INC) -s -o $@ $(SRCS) -lm

build/mjcore: $(SRCS) core.h human.h greedy.c memo.h fasttile.h $(GEN)
	$(CC) $(CFLAGS) $(INC) -o $@ $(SRCS) -lm

clean:
	rm -rf build MJCORE.TTP MJCORE_F.TTP MAHJONG.APP MAHJNG_F.APP MAHJNG_V.APP

# TT / Falcon with an FPU
MJCORE_F.TTP: $(SRCS) core.h human.h greedy.c memo.h fasttile.h $(GEN)
	$(CROSS) $(CFLAGS) -m68020-60 $(INC) -s -o $@ $(SRCS) -lm
