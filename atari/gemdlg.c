/* Menu, dialogs and the saved settings (CF-Lib). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gem.h>
#include <cflib.h>
#include "gemdlg.h"
#include "aesfix.h"
#include "font.h"
#include "mj_rsc.h"

#define INF_NAME "MAHJONG.INF"

Settings cfg = { 4, 10, 1000, 0, 1, 0, 0, 0, 0 };

static OBJECT *menu, *info, *opt, *pop_rounds, *pop_limit, *pop_level;
static WDIALOG *wd_info, *wd_opt, *wd_score;
static OBJECT *buttons, *score;
static char *label[32], *score_line[SCORE_LINES];     /* the resource's strings */
static short sheet_vh;                       /* the table's VDI handle */
static short sheet_cw;              /* a column of the sheet, in pixels */
static const short limits[4] = { 500, 1000, 2000, 0 };
extern OBJECT *cf_alert_box;

char *rs_str(int i)
{
    char **p = NULL;

    rsrc_gaddr(R_FRSTR, i, &p);
    return p ? *p : "";
}

int alert(int string, int def, int undo)
{
    return do_walert(def, undo, rs_str(string), rs_str(FS_WINTITLE));
}

/* ---- settings --------------------------------------------------------- */

static void inf_path(char *s, size_t n)
{
    snprintf(s, n, "%s%s", gl_appdir, INF_NAME);
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

void settings_load(void)
{
    char path[300], line[80];
    int a, b, c, d;
    FILE *f;

    inf_path(path, sizeof path);
    f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "rounds=%d", &a) == 1) cfg.rounds = clamp(a, 1, 4);
        else if (sscanf(line, "level=%d", &a) == 1) cfg.level = clamp(a, 0, 10);
        else if (sscanf(line, "limit=%d", &a) == 1) cfg.limit = clamp(a, 0, 2000);
        else if (sscanf(line, "seven=%d", &a) == 1) cfg.seven = a != 0;
        else if (sscanf(line, "flowers=%d", &a) == 1) cfg.flowers = a != 0;
        else if (sscanf(line, "window=%d %d %d %d", &a, &b, &c, &d) == 4) {
            cfg.x = a; cfg.y = b; cfg.w = c; cfg.h = d;
        }
    }
    fclose(f);
}

int settings_save(void)
{
    char path[300];
    FILE *f;

    inf_path(path, sizeof path);
    f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "rounds=%d\nlevel=%d\nlimit=%d\nseven=%d\nflowers=%d\n",
            cfg.rounds, cfg.level, cfg.limit, cfg.seven, cfg.flowers);
    if (cfg.w) fprintf(f, "window=%d %d %d %d\n", cfg.x, cfg.y, cfg.w, cfg.h);
    return fclose(f) == 0;
}

/* ---- dialogs ----------------------------------------------------------- */

/* show entry n of a popup in its box */
static void set_box(short box, OBJECT *pop, int n)
{
    char s[32];

    get_string(pop, n + 1, s);
    set_string(opt, box, s);
}

static int get_box(short box, OBJECT *pop, int entries)
{
    char s[32], t[32];
    int i;

    get_string(opt, box, s);
    for (i = 0; i < entries; i++) {
        get_string(pop, i + 1, t);
        if (!strcmp(s, t)) return i;
    }
    return 0;
}

static int info_exit(WDIALOG *wd, short obj)
{
    (void)wd; (void)obj;
    return 1;
}

static int opt_exit(WDIALOG *wd, short obj)
{
    (void)wd;
    obj &= 0x7fff;                  /* bit 15: double click */
    switch (obj) {
    case O_RLABEL: case O_RPOP:     /* a label (Alt + letter) opens too */
        handle_popup(opt, O_RPOP, pop_rounds, ROOT, POP_OPEN);
        return 0;
    case O_LLABEL: case O_LPOP:
        handle_popup(opt, O_LPOP, pop_limit, ROOT, POP_OPEN);
        return 0;
    case O_DLABEL: case O_DPOP:
        handle_popup(opt, O_DPOP, pop_level, ROOT, POP_OPEN);
        return 0;
    case O_OK:
        cfg.rounds = get_box(O_RPOP, pop_rounds, 4) + 1;
        cfg.limit = limits[get_box(O_LPOP, pop_limit, 4)];
        cfg.level = get_box(O_DPOP, pop_level, 11);
        cfg.seven = get_state(opt, O_SEVEN, OS_SELECTED) != 0;
        cfg.flowers = get_state(opt, O_FLOWERS, OS_SELECTED) != 0;
        if (!settings_save()) alert(AL_NOSAVE, 1, 1);
        return 1;
    }
    return 1;
}

void dlg_about(void)
{
    open_wdial(wd_info, -1, -1);
}

void dlg_options(void)
{
    int i;

    if (!(wd_opt->mode & WD_OPEN)) {
        set_box(O_RPOP, pop_rounds, cfg.rounds - 1);
        for (i = 0; i < 3 && limits[i] != cfg.limit; i++)
            ;
        set_box(O_LPOP, pop_limit, i);
        set_box(O_DPOP, pop_level, cfg.level);
        set_state(opt, O_SEVEN, OS_SELECTED, cfg.seven);
        set_state(opt, O_FLOWERS, OS_SELECTED, cfg.flowers);
    }
    open_wdial(wd_opt, -1, -1);
}

void menu_done(int title)
{
    menu_tnormal(menu, title, 1);
}

/* ---- the table's buttons ------------------------------------------------ */

void button_size(int obj, short *w, short *h)
{
    *w = buttons[obj].ob_width;
    *h = buttons[obj].ob_height;
}

char *button_text(int obj) { return label[obj]; }

int button_shortcut(int obj)
{
    short state = buttons[obj].ob_state;
    return state & OS_WHITEBAK ? (state >> 8) & 0x7f : -1;
}

static void button_place(int obj, int x, int y)
{
    buttons[ROOT].ob_x = buttons[ROOT].ob_y = 0;
    buttons[obj].ob_x = x;
    buttons[obj].ob_y = y;
}

/* The object draws the button without its text; the caller writes that in
   the game's own font. */
void button_draw(int obj, int x, int y, const short *clip, int selected)
{
    short state = buttons[obj].ob_state;
    char first = label[obj][0];

    button_place(obj, x, y);
    label[obj][0] = 0;
    if (selected) buttons[obj].ob_state = state | OS_SELECTED;
    objc_draw(buttons, obj, 0, clip[0], clip[1],
              clip[2] - clip[0] + 1, clip[3] - clip[1] + 1);
    buttons[obj].ob_state = state;
    label[obj][0] = first;
}

/* ---- the score sheet ---------------------------------------------------- */

/* A line of the sheet.  It was written for a font of one width: every part
   that follows two or more spaces starts at its column, and a number there
   ends where it would, so that the columns stay straight. */
static short __CDECL draw_line(PARMBLK *p)
{
    const char *s = (const char *)p->pb_parm;
    int cw = sheet_cw, col = 0;
    short clip[4];
    char part[SCORE_CHARS + 2];

    clip[0] = p->pb_xc; clip[1] = p->pb_yc;
    clip[2] = p->pb_xc + p->pb_wc - 1; clip[3] = p->pb_yc + p->pb_hc - 1;
    vs_clip(sheet_vh, 1, clip);
    while (s[col]) {
        int end, n = 0, x, digits = 0;

        if (s[col] == ' ') { col++; continue; }
        for (end = col; s[end] && !(s[end] == ' ' &&
                                    (!s[end+1] || s[end+1] == ' ')); end++)
            part[n++] = s[end];
        part[n] = 0;
        x = p->pb_x + col * cw;
        while (strchr("+-0123456789", part[digits]) && part[digits]) digits++;
        if (digits && (!part[digits] || part[digits] == ' ')) {
            char keep = part[digits];

            part[digits] = 0;
            x += digits * cw - font_width(part);
            font_text(sheet_vh, x, p->pb_y, part, G_BLACK, G_LWHITE);
            part[digits] = keep;
            x = p->pb_x + (col + digits) * cw;
            font_text(sheet_vh, x, p->pb_y, part + digits, G_BLACK, G_LWHITE);
        } else
            font_text(sheet_vh, x, p->pb_y, part, G_BLACK, G_LWHITE);
        col = end;
    }
    vs_clip(sheet_vh, 0, clip);
    return p->pb_currstate;
}

static int score_exit(WDIALOG *wd, short obj)
{
    (void)wd; (void)obj;
    score_done();
    return 1;
}

void score_show(char (*line)[SCORE_CHARS + 1], int lines)
{
    int i;

    score_close();
    for (i = 0; i < SCORE_LINES; i++)
        sprintf(score_line[i], "%-*.*s", SCORE_CHARS, SCORE_CHARS,
                i < lines ? line[i] : "");
    open_wdial(wd_score, -1, -1);
}

void score_close(void)
{
    if (wd_score->mode & WD_OPEN) close_wdial(wd_score);
}

void score_top(void)
{
    open_wdial(wd_score, -1, -1);
}

static OBJECT *tree(int n)
{
    OBJECT *t;

    rsrc_gaddr(R_TREE, n, &t);
    return t;
}

static OBJECT *prepared(int n)
{
    OBJECT *t = tree(n);

    fix_dial(t);
    aesfix_userdefs(t);
    return t;
}

void dlg_init(short vh)
{
    sheet_vh = vh;
    menu = tree(MENU);
    info = prepared(INFODLG);
    opt = prepared(OPTDLG);
    pop_rounds = prepared(POP_ROUNDS);
    pop_limit = prepared(POP_LIMIT);
    pop_level = prepared(POP_LEVEL);
    buttons = tree(BUTTONS);
    for (int i = B_PASS; i <= B_MAHJONG; i++)
        label[i] = buttons[i].ob_spec.free_string;   /* before fix_dial() */
    fix_dial(buttons);
    aesfix_userdefs(buttons);
    score = tree(SCOREDLG);
    for (int i = 0; i < SCORE_LINES; i++)
        score_line[i] = score[S_LINE0 + i].ob_spec.free_string;
    fix_dial(score);
    {
        short d;
        graf_handle(&sheet_cw, &d, &d, &d);
    }
    for (int i = 0; i < SCORE_LINES; i++) {
        static USERBLK blk[SCORE_LINES];

        blk[i].ub_code = draw_line;
        blk[i].ub_parm = (long)score_line[i];
        score[S_LINE0 + i].ob_type = G_USERDEF;
        score[S_LINE0 + i].ob_spec.userblk = &blk[i];
    }
    aesfix_userdefs(score);
    wd_score = create_wdial_kind(score, NULL, 0, WOCB_NULL, score_exit,
                                 NAME | MOVER | CLOSER);
    aesfix_userdefs(cf_alert_box);
    set_mdial_wincb(mdial_messages);
    wd_info = create_wdial_kind(info, NULL, 0, WOCB_NULL, info_exit,
                                NAME | MOVER | CLOSER);
    wd_opt = create_wdial_kind(opt, NULL, 0, WOCB_NULL, opt_exit,
                               NAME | MOVER | CLOSER);
    create_menu(menu);
    aesfix_userdefs(menu);
}

void dlg_exit(void)
{
    delete_wdial(wd_info);
    delete_wdial(wd_opt);
    delete_wdial(wd_score);
    delete_menu();
}
