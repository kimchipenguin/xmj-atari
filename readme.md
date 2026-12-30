# XMJ for the Atari

Port of J. C. Bradfield's Mah-Jong for Unix 1.17.2 (GPL v2 or later),
https://mahjong.julianbradfield.org/

To play, download the zip from the Releases page; the player manual is
`README.TXT`.

* `upstream/`  the released sources, unmodified
* `atari/`     the single-program core: server and four computer players,
               messages passed in memory

In `atari/`: `make` (MJCORE.TTP, 68000), `make MJCORE_F.TTP` (68020-60 + FPU),
`make host` (build/mjcore).  `MJCORE [-q] [seed]`, Control+Q quits.

## State (2026-12-30)

Whole games run on the host (seeds 1-200; ASan/UBSan clean on seed 5).
`make gem` builds `MAHJONG.APP` (68000), `MAHJNG_F.APP` (68020-60 + FPU)
and `MAHJNG_V.APP` (ColdFire), which need `MAHJONG.RSC`; `make dist` puts
them with the manuals into `dist/`.  CF-Lib and GEMlib must be in the
compiler's sysroot.

* `ui_gem.c`: window, table and events; `human.h` + the end of `bot.c`: the
  human seat
* `gemdlg.c`: menu, About and Options dialogs, `MAHJONG.INF`;
  `tools/mkrsc.py` writes `MAHJONG.RSC` and `mj_rsc.h`
* `reset.c`: "New game" restores the game's variables, which lie between
  `gd_first.o` and `gd_last.o` (keep that link order; new game modules go
  between them).  Heap memory of the old game is not freed.
* `aesfix.c`: CF-Lib dialogs on TOS 1.x-4.x
* `tools/mktiles.py`: `tiles_art.h` from upstream's tiles-v1

Controls: click a tile twice to discard (or cursor left/right + Return);
P pass, C chow, U pung, K kong, M mah-jong; Return/Space continue; ^N new
game, ^P options, ^Q quit.  Arguments: a number is the
first deal, `-a` plays by itself.

The claim buttons are AES objects (tree BUTTONS) drawn into the table
window; CF-Lib underlines no exit buttons, so `ui_gem.c` draws the shortcut
line.  The score sheet is a CF-Lib window dialog (SCOREDLG); the game waits
until Continue or its closer.

Tiles (`tools/mktiles.py`): 25x35 (upstream's art, trimmed), 37x52 and
50x70 (circles and bamboo drawn anew, the rest enlarged from upstream's
art, drawn with a side edge).  The largest size whose table fits the
window is used: work area 904x482 and 1216x626 for the large ones.
`mktiles.py SRC tiles_art.h PREFIX` also writes preview pictures.

Text: Playfair Display (SIL OFL, `fonts/`), turned into 1-bit glyphs by
`tools/mkfont.swift` (`swiftc` it, then `mkfont fonts/PlayfairDisplay.ttf
font_art.h preview.png`); no GDOS needed.  Table, buttons and score sheet
use it; menu and dialogs are the AES's.

Window: smallest work area 616x350.  A GEM window with a size gadget needs
about 644x390, so it is resizable on 640x480 and up and fixed on 640x400.

Options: rounds, score limit, seven pairs, flowers (set in the server's
default option table) and difficulty (the bots' `randomness`).

Not done: choosing which sets to score, redraws while a computer player
thinks, inline manual.

Drawing: `ui_gem.c` keeps a list of what the window shows and paints only
the differences (about 5 tiles an update instead of the whole table).
`test/verify.sh` compares that with a full repaint; it needs a test build
with a repaint key.

Tests: `sh compare.sh` (bot games against the reference), `test/human.sh`
(200 games, human seat answering at random), `test/gem.sh st-mono|st104|
falcon DIR SCRIPT` (GEM program driven by keys, screenshots),
`test/shots.sh falcon|st-mono`.  Checked in Hatari: EmuTOS ST mono, TOS 1.04
mono, Falcon VGA colour.  Not checked: any mouse use (menu, popups, tile
clicks, size gadget), MiNT/MagiC, FireBee, ST Medium, TT.

Speed in Hatari, seconds per discard with four computer players
(seed 1, hands 1-2):

| machine                       | first version | 2026-12-30 |
|-------------------------------|---------------|------------|
| ST 8 MHz                      | 12-16         | about 2.5-3 |
| Falcon 030 16 MHz, soft float | 3-5           | 0.6-0.75   |
| Falcon 030 + 68882            | 1.5-3         | 0.3-0.4    |

What made the difference, none of it changing a decision (`sh compare.sh`,
200 games against `build/ref`, the logs of the unmodified bot):

* `winrule.c`: reject hands that cannot split into sets before the upstream
  win search (the largest gain)
* `greedy.c` + `memo.h` (local copy of upstream's): cache of eval()
  results and of per-tile values, inline tile-row copies
* `fasttile.h`: suit_of()/value_of() by table
* `server.c`: no gettimeofday() (converts the date on TOS)

Tools: `test/bench.sh st|falcon|falconfpu`, `test/profile.sh`.
Now on top of the ST profile: soft-float `__muldf3` (34 %) and `__adddf3`.

Seen once on the ST: `Error 175 Can't kong now` (server rejecting a bot's
claim); the game went on.  TT runs printed nothing in Hatari (not looked at).
