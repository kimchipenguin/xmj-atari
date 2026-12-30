#include <gem.h>
#include "font.h"
#include "font_art.h"

static int glyph(int c)
{
    return c > 32 && c < 127 ? c - 32 : 0;
}

int font_width(const char *s)
{
    int w = 0;

    while (*s) w += font_adv[glyph((unsigned char)*s++)];
    return w;
}

/* Anti-aliasing: the edge pixels get colours between ink and paper.  With
   more than 8 planes one pen is given that colour while it is drawn (the
   pixels keep it); with 8 planes the nearest of the 256 colours is used.
   With fewer colours the letters are drawn in one colour. */
#define SPARE_PEN 254
static int depth;                       /* planes, or 0: no anti-aliasing */

void font_init(short vh)
{
    short out[57];

    vq_extnd(vh, 1, out);
    depth = out[4] >= 8 ? out[4] : 0;
}

static int nearest(short vh, const short *want)
{
    long best = 0x7fffffffL;
    short rgb[3];
    int i, pen = G_BLACK;

    for (i = 0; i < 256; i++) {
        long r, g, b, d;

        vq_color(vh, i, 1, rgb);
        r = rgb[0] - want[0]; g = rgb[1] - want[1]; b = rgb[2] - want[2];
        d = r * r + g * g + b * b;
        if (d < best) { best = d; pen = i; }
    }
    return pen;
}

/* the pens of the two in-between shades on a 256-colour screen */
static const short *shades(short vh, int ink, int paper)
{
    static struct { short ink, paper, pen[2]; } known[12];
    static int n, last;
    short a[3], b[3], want[3];
    int i, k, level;

    for (i = 0; i < n; i++)
        if (known[i].ink == ink && known[i].paper == paper)
            return known[i].pen;
    if (n < 12) i = n++;
    else i = last = (last + 1) % 12;
    known[i].ink = ink;
    known[i].paper = paper;
    vq_color(vh, ink, 1, a);
    vq_color(vh, paper, 1, b);
    for (level = 1; level <= 2; level++) {
        for (k = 0; k < 3; k++)
            want[k] = (a[k] * level + b[k] * (3 - level)) / 3;
        known[i].pen[level - 1] = nearest(vh, want);
    }
    return known[i].pen;
}

/* one pass over the string: its glyphs' bitmaps at "bits", "step" longs
   apart */
static void pass(short vh, int x, int y, const char *s,
                 const unsigned long *bits, int step, int pen)
{
    static MFDB screen;
    MFDB art;
    short xy[8], col[2];

    art.fd_w = FONT_W; art.fd_h = FONT_H; art.fd_wdwidth = FONT_W / 16;
    art.fd_stand = 0; art.fd_nplanes = 1;
    art.fd_r1 = art.fd_r2 = art.fd_r3 = 0;
    col[0] = pen; col[1] = G_WHITE;
    for (; *s; s++) {
        int g = glyph((unsigned char)*s);

        if (g) {
            art.fd_addr = (void *)(bits + (long)g * step);
            xy[0] = 0; xy[1] = 0; xy[2] = FONT_W - 1; xy[3] = FONT_H - 1;
            xy[4] = x - FONT_ORIGIN; xy[5] = y - 1;
            xy[6] = xy[4] + FONT_W - 1; xy[7] = xy[5] + FONT_H - 1;
            vrt_cpyfm(vh, MD_TRANS, xy, &art, &screen, col);
        }
        x += font_adv[g];
    }
}

void font_text(short vh, int x, int y, const char *s, int ink, int paper)
{
    short old[3], a[3], b[3], mix[3];
    const short *pen = 0;
    int k, level;

    if (!depth) {
        pass(vh, x, y, s, &font_bits[0][0], FONT_H, ink);
        return;
    }
    if (depth == 8)
        pen = shades(vh, ink, paper);
    else {
        vq_color(vh, ink, 1, a);
        vq_color(vh, paper, 1, b);
        vq_color(vh, SPARE_PEN, 0, old);
    }
    for (level = 1; level <= 2; level++) {
        if (!pen) {
            for (k = 0; k < 3; k++)
                mix[k] = (a[k] * level + b[k] * (3 - level)) / 3;
            vs_color(vh, SPARE_PEN, mix);
        }
        pass(vh, x, y, s, &font_aa[0][level - 1][0], 3 * FONT_H,
             pen ? pen[level - 1] : SPARE_PEN);
    }
    if (!pen) vs_color(vh, SPARE_PEN, old);
    pass(vh, x, y, s, &font_aa[0][2][0], 3 * FONT_H, ink);
}
