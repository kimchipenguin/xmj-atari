/* Playfair Display drawn from bitmaps in the program (font_art.h): no GDOS
   and no installed font is needed.  y is the top of a 16-pixel text line;
   a glyph may reach one pixel above and below it. */
#ifndef FONT_H_
#define FONT_H_

int font_width(const char *s);
void font_init(short vh);          /* looks at the screen's depth */
/* "paper": the colour under the text, which anti-aliasing blends with */
void font_text(short vh, int x, int y, const char *s, int ink, int paper);

#endif
