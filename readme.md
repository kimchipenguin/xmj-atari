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

Not done: choosing which sets to score, redraws while a computer player
thinks, inline manual.
