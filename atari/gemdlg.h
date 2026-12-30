/* Menu, dialogs and the saved settings. */
#ifndef GEMDLG_H
#define GEMDLG_H
#include <gem.h>

typedef struct {
    short rounds;                   /* 1..4 */
    short level;                    /* 0..10, difficulty */
    short limit;                    /* score limit, 0 = none */
    short seven, flowers;
    short x, y, w, h;               /* window, w = 0: not saved yet */
} Settings;
extern Settings cfg;

void dlg_init(short vh);            /* after init_app() */
void dlg_exit(void);
void dlg_about(void);
void dlg_options(void);
void settings_load(void);
int settings_save(void);
void menu_done(int title);
int alert(int string, int def, int undo);
char *rs_str(int i);

/* the buttons of the table window (objects of the BUTTONS tree) */
void button_size(int obj, short *w, short *h);
int button_shortcut(int obj);       /* letter to underline, or -1 */
char *button_text(int obj);         /* may be overwritten, same length */
void button_draw(int obj, int x, int y, const short *clip, int selected);

/* the score sheet */
#define SCORE_LINES 18
#define SCORE_CHARS 72              /* of one line, more than the longest */
void score_show(char (*line)[SCORE_CHARS + 1], int lines);
void score_close(void);
void score_top(void);

/* in ui_gem.c: the score sheet was closed */
void score_done(void);

/* from ui_gem.c, while a CF-Lib alert is open */
void mdial_messages(short *msg);
#endif
