/* GEM window interface: one person against three computer players.
   Needs 640x400 or more.  "-a" plays by itself (for testing), a number
   is the first deal. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <setjmp.h>
#include <gem.h>
#include "sysdep.h"
#include "core.h"
#include "human.h"
#include "tiles_art.h"
#include "font.h"
#include "gemdlg.h"
#include "reset.h"
#include "mj_rsc.h"

/* CF-Lib's start and end (its header clashes with the game's) */
void init_app(char *rsc);
void exit_gem(void);
short message_wdial(short *msg);
short key_wdial(short key, short state);
short click_wdial(short clicks, short x, short y, short state, short button);
void bot_skill(double randomness);

int quiet = 1;
long _stksize = 128 * 1024L;

#define WORK_W 616                      /* the smallest work area */
#define WORK_H 350
#define FIXED (NAME | CLOSER | MOVER)
#define SIZABLE (FIXED | SIZER | FULLER)
#define STEP (tw + 1)
#define SIDE (4 * STEP + 4)             /* width of the left/right columns */
#define KEY_NEW 14                      /* Control+N */
#define KEY_OPTIONS 16                  /* Control+P */
#define KEY_QUIT 17                     /* Control+Q */
#define BACK_TILE 0

typedef struct { short x, y, w, h; } Box;

static short aes_handle, vh, win = -1, cw, ch;
static Box work;
static int demo, opened, dealt, over, full;
static Box desk;
/* a green table with white writing where there are colours for it; the
   name of the player whose turn it is gets a box */
static short table_col = G_WHITE, ink_col = G_BLACK;
static short mark_col = G_BLACK, mark_ink = G_WHITE;
static short turn_col = G_BLACK;        /* around my black box */
/* large tiles: the side edge and the back */
static short side_col = G_WHITE, back_col = G_BLACK, side_pattern = 1;
static jmp_buf restart;
static short kind = SIZABLE;            /* FIXED where that does not fit */
static long deal;                       /* the seed of this game */
/* The tiles come in LOOKS sizes; the largest that fits the window is used. */
static const Look *look = &looks[0];
#define tw (look->w)
#define th (look->h)
static int dx;                          /* room left and right of the table */
static int hand_y, button_y, sets_y;    /* the bottom rows */
/* the discards: a grid in the middle of the table */
static int pile_x, pile_y, pile_cols, pile_rows;
static int upright;             /* room to stand the side hands up */
static short green_pen = G_GREEN;       /* the bamboo */

/* what the table looks like beyond what the Game structure holds */
static struct { int id; Tile tile; } pile[140];
static int piled;
static Tile drawn = HiddenTile;         /* shown apart from the hand */
static int selected = -1;               /* index into hand[] */
static Tile hand[MAX_CONCEALED];
static int hand_n;
static char status[80];
static char result[SCORE_LINES][SCORE_CHARS + 1];  /* end of hand panel */
static int result_n, panel;

typedef struct { Box box; int obj, action, arg; } Button;
enum { A_PASS, A_CHOW, A_PUNG, A_KONG, A_OWNKONG, A_MAHJONG };
#define GROW 4                          /* a 3D button is drawn this much
                                           larger than its object */
#define BUTTON_GAP 24                   /* between two objects, so 16
                                           between what is drawn */
static Button button[14];
static int pressed = -1;                /* the object held down */
static int buttons;

/* ---- drawing --------------------------------------------------------- */

static void fill(int x, int y, int w, int h, int colour)
{
    short r[4];
    r[0] = x; r[1] = y; r[2] = x + w - 1; r[3] = y + h - 1;
    vsf_color(vh, colour);
    vr_recfl(vh, r);
}

static void frame(int x, int y, int w, int h, int colour)
{
    short p[10];
    p[0] = x; p[1] = y; p[2] = x + w - 1; p[3] = y;
    p[4] = p[2]; p[5] = y + h - 1; p[6] = x; p[7] = p[5]; p[8] = x; p[9] = y;
    vsl_color(vh, colour);
    v_pline(vh, 5, p);
}

static void picture(int x, int y, Tile t)
{
    static const short colour[TILE_LAYERS] = { G_BLACK, G_RED, G_GREEN,
                                               G_BLUE, G_YELLOW };
    /* layer 2 is drawn with the darkest good green there is */
    static MFDB screen;
    MFDB art;
    short xy[8], col[2];
    int i, n = tile_index[t >= 0 && t < 80 ? t : 0];
    int plane = look->ah * look->words;

    art.fd_w = 16 * look->words; art.fd_h = look->ah;
    art.fd_wdwidth = look->words;
    art.fd_stand = 0; art.fd_nplanes = 1;
    art.fd_r1 = art.fd_r2 = art.fd_r3 = 0;
    xy[0] = 0; xy[1] = 0; xy[2] = look->aw - 1; xy[3] = look->ah - 1;
    xy[4] = x; xy[5] = y; xy[6] = x + look->aw - 1; xy[7] = y + look->ah - 1;
    col[1] = G_WHITE;
    for (i = 0; i < TILE_LAYERS; i++)
        if (tile_used[n] & (1 << i)) {
            art.fd_addr = (void *)(look->bits + (n * TILE_LAYERS + i) * plane);
            col[0] = i == 2 ? green_pen : colour[i];
            vrt_cpyfm(vh, MD_TRANS, xy, &art, &screen, col);
        }
}

/* a rectangle with its corners rounded off by r (3 or 4) pixels */
static void rounded(int x, int y, int w, int h, int r, int colour)
{
    static const char inset[2][4] = { { 2, 1, 0, 0 }, { 3, 1, 1, 0 } };
    int k;

    for (k = 0; k < r; k++) {
        int in = inset[r > 3][k];
        fill(x + in, y + k, w - 2 * in, 1, colour);
        fill(x + in, y + h - 1 - k, w - 2 * in, 1, colour);
    }
    fill(x, y + r, w, h - 2 * r, colour);
}

/* The large sizes: a tile with a side edge to the right and below, like a
   real one lying on the table. */
static void draw_block(int x, int y, int bw, int bh, Tile t, int marked)
{
    int e = look->edge, w = bw - e, h = bh - e, r = e;
    int rim = marked ? 3 : 1;

    rounded(x + e, y + e, w, h, r, G_BLACK);
    rounded(x + e + 1, y + e + 1, w - 2, h - 2, r, side_col);
    if (side_pattern) {                 /* mono: a grey side */
        vsf_interior(vh, FIS_PATTERN);
        vsf_style(vh, 2);
        rounded(x + e + 1, y + e + 1, w - 2, h - 2, r, G_BLACK);
        vsf_interior(vh, FIS_SOLID);
    }
    rounded(x, y, w, h, r, marked ? G_RED : G_BLACK);
    rounded(x + rim, y + rim, w - 2 * rim, h - 2 * rim, r, G_WHITE);
    if (t != BACK_TILE) {
        picture(x + 2, y + 2, t);
        return;
    }
    if (side_pattern) {
        vsf_interior(vh, FIS_PATTERN);
        vsf_style(vh, 4);
        fill(x + 4, y + 4, w - 8, h - 8, G_BLACK);
        vsf_interior(vh, FIS_SOLID);
    } else {
        rounded(x + 1, y + 1, w - 2, h - 2, r, back_col);
        frame(x + 4, y + 4, w - 8, h - 8, G_YELLOW);
        frame(x + 6, y + 6, w - 12, h - 12, G_YELLOW);
    }
}

/* the small size: a flat tile */
static void draw_flat(int x, int y, int w, int h, Tile t)
{
    fill(x, y, w, h, G_WHITE);
    frame(x, y, w, h, G_BLACK);
    if (t == BACK_TILE) {               /* hatched, not solid */
        vsf_interior(vh, FIS_PATTERN);
        vsf_style(vh, 4);
        fill(x + 2, y + 2, w - 4, h - 4, G_RED);
        vsf_interior(vh, FIS_SOLID);
        return;
    }
    picture(x + 2, y + 2, t);           /* inside the border */
}

static void draw_tile(int x, int y, Tile t)
{
    if (look->edge) draw_block(x, y, tw, th, t, 0);
    else draw_flat(x, y, tw, th, t);
}

static const char *wind_name(TileWind w)
{
    static const char *const n[] = { "?", "East", "South", "West", "North" };
    return n[w <= NorthWind ? w : 0];
}

static int set_size(const TileSet *s)
{
    switch (s->type) {
    case Empty: return 0;
    case Pair: case ClosedPair: return 2;
    case Kong: case ClosedKong: return 4;
    default: return 3;
    }
}

/* What the window shows: a list of items, rebuilt whenever the table may
   have changed and compared with what was there, so that only the
   differences are painted.  Positions are relative to the work area. */
enum { I_TILE, I_TEXT, I_BUTTON, I_NAME, I_BACKS, I_SIDEBACK, I_ME };
typedef struct { short x, y, w, h, type, value; char s[52]; } Item;
#define MAX_ITEMS 256
static Item items[2][MAX_ITEMS], *shown = items[0];
static int shown_n;
static Item *next;                      /* the list being built */
static int next_n;
static const short *clipping;           /* the rectangle being painted */

static void put(int type, int x, int y, int w, int h, int value,
                const char *str)
{
    Item *it;

    if (next_n == MAX_ITEMS) return;
    it = &next[next_n++];
    it->type = type; it->x = x; it->y = y; it->w = w; it->h = h;
    it->value = value;
    strncpy(it->s, str, sizeof it->s - 1);
    it->s[sizeof it->s - 1] = 0;
}

/* a player's name line; "active": it is this player's turn */
static void put_name(int x, int y, const char *str, int active)
{
    put(I_NAME, x - 3, y - 1, font_width(str) + 6, ch + 2, active, str);
}

/* is it the turn of the player at "rel" (0 me, 1 right, ...)? */
static int turn_of(int rel)
{
    return (human_game()->player - human_seat() + NUM_SEATS) % NUM_SEATS == rel;
}

static void put_tile(int x, int y, Tile t)
{
    put(I_TILE, x, y, tw, th, t, "");
}

static void put_text(int x, int y, const char *str)
{
    if (*str) put(I_TEXT, x - 2, y - 1, font_width(str) + 4, ch + 2, 0, str);
}

/* one declared set; returns its width */
static int put_set(int x, int y, const TileSet *s)
{
    int i, n = set_size(s);
    for (i = 0; i < n; i++) {
        Tile t = s->tile;
        if (s->type == Chow || s->type == ClosedChow) t += i;
        if (s->type == ClosedKong && (i == 1 || i == 2)) t = BACK_TILE;
        put_tile(x + i * STEP, y, t);
    }
    return n * STEP;
}

static PlayerP at(int rel)              /* 0 me, 1 right, 2 across, 3 left */
{
    return human_game()->players[(human_seat() + rel) % NUM_SEATS];
}

static void player_line(char *s, PlayerP p)
{
    sprintf(s, "%s %s %d", p->name ? p->name : "", wind_name(p->wind),
            p->cumulative_score);
}

/* the line across the middle of the table, between Across and my sets */
static int middle(void) { return (ch + th + 2 + sets_y) / 2; }

/* A side player's column: the name in the middle of the height, the sets
   and flowers in rows below it, then above it.  Their hand lies face
   down, either upright along the column (facing the other one across the
   table) or, in a low window, under the name. */
static void put_side(int rel, int x)
{
    PlayerP p = at(rel);
    char s[48];
    int i, k, y, name_y, names_h = 3 * ch + 2, n_rows = 0, used = 0;
    short row[16];

    if (!upright) names_h += th / 2 + 6;
    name_y = middle() - names_h / 2;
    for (y = name_y + names_h + 2; y + th <= hand_y - 2 && n_rows < 16;
         y += th + 1)
        row[n_rows++] = y;
    for (y = name_y - th - 2; y >= 0 && n_rows < 16; y -= th + 1)
        row[n_rows++] = y;

    sprintf(s, "%.6s %s", p->name ? p->name : "", wind_name(p->wind));
    put_name(x, name_y, s, turn_of(rel));
    sprintf(s, "%d", p->cumulative_score);
    put_text(x, name_y + ch, s);
    sprintf(s, "%d tiles", p->num_concealed);
    put_text(x, name_y + 2 * ch, s);

    if (upright) {
        int top = ch + th + 6, room = sets_y - 4 - top;
        int step = (room - tw) / 14, n = p->num_concealed;
        int hx = rel == 3 ? SIDE + dx : work.w - SIDE - dx - th;

        if (step > tw + 1) step = tw + 1;
        if (n % 3 == 2) n--;    /* the drawn tile moves no other */
        y = top + (room - (n - 1) * step - tw) / 2;
        for (i = 0; i < p->num_concealed && i < 14; i++)
            put(I_SIDEBACK, hx, y + i * step, th, tw, 0, "");
    } else
        put(I_BACKS, x, name_y + 3 * ch + 2, 4 * STEP, th / 2 + 4,
            p->num_concealed, "");

    for (i = 0; i < MAX_TILESETS && used < n_rows; i++)
        if (p->tilesets[i].type != Empty)
            put_set(x, row[used++], &p->tilesets[i]);
    for (i = 0; i < p->num_specials && i < 8; i++) {
        k = used + i / 4;
        if (k < n_rows)
            put_tile(x + (i % 4) * STEP, row[k], p->specials[i]);
    }
}

static void put_across(void)
{
    PlayerP p = at(2);
    int i, x = SIDE + 4 + dx;
    char s[64];

    player_line(s, p);
    if (p->num_specials)
        sprintf(s + strlen(s), "  %d flower%s/season", p->num_specials,
                p->num_specials > 1 ? "s" : "");
    put_name(x, 1, s, turn_of(2));
    for (i = 0; i < MAX_TILESETS; i++)
        if (p->tilesets[i].type != Empty)
            x += put_set(x, ch + 2, &p->tilesets[i]) + 5;
    for (i = 0; i < p->num_concealed && x + tw <= work.w; i++, x += STEP)
        put_tile(x, ch + 2, BACK_TILE);
}

static void add_button(int *x, int obj, int action, int arg)
{
    Button *b = &button[buttons++];
    b->obj = obj;
    b->action = action;
    b->arg = arg;
    b->box.x = *x;
    b->box.y = button_y;
    button_size(obj, &b->box.w, &b->box.h);
    *x += b->box.w + BUTTON_GAP;
}

/* the buttons that make sense now, left to right */
static void make_buttons(void)
{
    Tile t = human_game()->tile;
    int i, x = SIDE + 4 + dx;

    buttons = 0;
    if (panel) return;
    if (prompt.ask == ASK_CLAIM) {
        add_button(&x, B_PASS, A_PASS, 0);
        for (i = 0; i < 3; i++)
            if (prompt.can_chow[i]) {
                char *s = button_text(B_CHOW0 + i) + 5;     /* "Chow 123" */
                int k;
                for (k = 0; k < 3; k++) s[k] = '0' + value_of(t) - i + k;
                add_button(&x, B_CHOW0 + i, A_CHOW, i);
            }
        if (prompt.can_pung) add_button(&x, B_PUNG, A_PUNG, 0);
        if (prompt.can_kong) add_button(&x, B_KONG, A_KONG, 0);
        if (prompt.can_mahjong) add_button(&x, B_MAHJONG, A_MAHJONG, 0);
    } else if (prompt.ask == ASK_TURN) {
        for (i = 0; i < prompt.own_kongs && i < 3; i++) {
            strncpy(button_text(B_OWN0 + i) + 5,            /* "Kong 1B" */
                    tile_code(prompt.own_kong[i]), 2);
            add_button(&x, B_OWN0 + i, A_OWNKONG, i);
        }
        if (prompt.can_mahjong) add_button(&x, B_MAHJONG, A_MAHJONG, 0);
    }
}

/* A long row of buttons is closed up, so that the question beside it stays
   in the window. */
static void fit_buttons(void)
{
    Button *last;
    int i, over, cut;

    if (buttons < 2) return;
    last = &button[buttons-1];
    over = last->box.x + last->box.w + 10 + font_width(status) + 4 - work.w;
    if (over <= 0) return;
    cut = (over + buttons - 2) / (buttons - 1);
    if (cut > BUTTON_GAP - 2 * GROW - 2) cut = BUTTON_GAP - 2 * GROW - 2;
    for (i = 1; i < buttons; i++)
        button[i].box.x -= i * cut;
}

/* my concealed tiles, sorted, the drawn one last */
static void sort_hand(void)
{
    PlayerP p = human_player();
    int i, j, apart = 0;

    hand_n = 0;
    for (i = 0; i < p->num_concealed; i++) {
        Tile t = p->concealed[i];
        if (!apart && drawn != HiddenTile && t == drawn) { apart = 1; continue; }
        for (j = hand_n++; j > 0 && hand[j-1] > t; j--) hand[j] = hand[j-1];
        hand[j] = t;
    }
    if (apart) hand[hand_n++] = drawn;
    else drawn = HiddenTile;
    if (selected >= hand_n) selected = hand_n - 1;
}

static int hand_x(int i)
{
    return SIDE + 4 + dx + i * STEP + (drawn != HiddenTile && i == hand_n - 1 ? 8 : 0);
}

static void put_mine(void)
{
    PlayerP p = at(0);
    int i, x = SIDE + 4 + dx;
    char s[64];

    for (i = 0; i < MAX_TILESETS; i++)
        if (p->tilesets[i].type != Empty)
            x += put_set(x, sets_y, &p->tilesets[i]) + 5;
    x += 8;
    for (i = 0; i < p->num_specials && i < 8 && x + tw < work.w - SIDE; i++, x += STEP)
        put_tile(x, sets_y, p->specials[i]);

    sprintf(s, "You  %s", wind_name(p->wind));    /* beside the hand */
    {
        int w, w2;
        char n[16];

        sprintf(n, "%d", p->cumulative_score);
        w = font_width(s);
        w2 = font_width(n);
        if (w2 > w) w = w2;
        strcat(s, "|");
        strcat(s, n);
        put(I_ME, 1, hand_y - 1, w + 14, 2 * ch + 8, turn_of(0), s);
    }
    for (i = 0; i < hand_n; i++)
        put_tile(hand_x(i), i == selected ? hand_y - 8 : hand_y, hand[i]);
}

/* what can still be drawn (the dead wall does not count), bottom right */
static void put_wall(void)
{
    const Game *g = human_game();
    char n[8];
    int left = g->wall.live_end - g->wall.live_used;
    int w = font_width("Tiles left"), x = work.w - w - 6;

    sprintf(n, "%d", left > 0 ? left : 0);
    put_text(x, hand_y + 2, "Tiles left");
    put_text(x + w - font_width(n), hand_y + 2 + ch, n);
}

static void put_pile(void)
{
    int i, x, y, row, mid = (pile_rows - 1) / 2;

    for (i = 0; i < piled && i < pile_rows * pile_cols; i++) {
        row = i / pile_cols;    /* from the middle row outwards */
        row = mid + (row & 1 ? (row + 1) / 2 : -(row / 2));
        x = pile_x + (i % pile_cols) * tw;
        y = pile_y + row * (th + 1);
        if (i == piled - 1 && look->edge)       /* marked: a red rim */
            put(I_TILE, x, y, tw, th, pile[i].tile, "*");
        else if (i == piled - 1)        /* marked: a frame around it */
            put(I_TILE, x - 1, y - 1, tw + 2, th + 2, pile[i].tile, "*");
        else
            put_tile(x, y, pile[i].tile);
    }
}

/* A side player's hand: n narrow tiles face down, each overlapping the one
   before.  Room for 14 in the width of the column. */
static void draw_backs(int x, int y, int w, int h, int n)
{
    int bw = tw * 3 / 5, step = (w - bw) / 13, i;

    for (i = 0; i < n && i < 14; i++, x += step) {
        fill(x, y, bw, h, G_WHITE);
        frame(x, y, bw, h, G_BLACK);
        if (look->edge && !side_pattern)
            fill(x + 2, y + 2, bw - 4, h - 4, back_col);
        else {                              /* hatched, as Across's */
            vsf_interior(vh, FIS_PATTERN);
            vsf_style(vh, 4);
            fill(x + 2, y + 2, bw - 4, h - 4,
                 side_pattern ? G_BLACK : G_RED);
            vsf_interior(vh, FIS_SOLID);
        }
    }
}

static void draw_item(const Item *it)
{
    int x = work.x + it->x, y = work.y + it->y;

    switch (it->type) {
    case I_TILE:
        if (it->s[0] && look->edge)
            draw_block(x, y, tw, th, it->value, 1);
        else if (it->s[0]) {
            draw_tile(x + 1, y + 1, it->value);
            frame(x, y, it->w, it->h, G_RED);
            frame(x + 2, y + 2, it->w - 4, it->h - 4, G_RED);
        } else
            draw_tile(x, y, it->value);
        break;
    case I_SIDEBACK:
        if (look->edge) draw_block(x, y, it->w, it->h, BACK_TILE, 0);
        else draw_flat(x, y, it->w, it->h, BACK_TILE);
        break;
    case I_BACKS:
        draw_backs(x, y, it->w, it->h, it->value);
        break;
    case I_TEXT:
        font_text(vh, x + 2, y + 1, it->s, ink_col, table_col);
        break;
    case I_NAME:
        if (it->value) fill(x, y, it->w, it->h, mark_col);
        font_text(vh, x + 3, y + 1, it->s, it->value ? mark_ink : ink_col,
                  it->value ? mark_col : table_col);
        break;
    case I_ME: {
        char name[52], *score;

        fill(x + 3, y + 3, it->w - 6, it->h - 6, G_BLACK);
        if (it->value) {        /* my turn: a second frame around it */
            frame(x, y, it->w, it->h, turn_col);
            frame(x + 1, y + 1, it->w - 2, it->h - 2, turn_col);
        }
        strcpy(name, it->s);
        score = strchr(name, '|');
        if (score) *score++ = 0;
        font_text(vh, x + 7, y + 4, name, G_WHITE, G_BLACK);
        if (score) font_text(vh, x + 7, y + 4 + ch, score, G_WHITE, G_BLACK);
        break;
    }
    case I_BUTTON: {
        int sc = button_shortcut(it->value);

        int bw = it->w - 2 * GROW, bh = it->h - 2 * GROW;
        int tx = x + GROW + (bw - font_width(it->s)) / 2;
        int ty = y + GROW + (bh - ch) / 2;
        short rgb = G_BLACK, pel;

        button_draw(it->value, x + GROW, y + GROW, clipping,
                    it->value == pressed);
        vs_clip(vh, 1, (short *)clipping);
        v_get_pixel(vh, x + GROW + 3, y + GROW + 3, &pel, &rgb);
        rgb = rgb == G_BLACK ? G_WHITE : G_BLACK;   /* on a dark face */
        font_text(vh, tx, ty, it->s, rgb,
                  rgb == G_WHITE ? G_BLACK : G_LWHITE);
        if (sc >= 0) {          /* the shortcut letter */
            char before[52], letter[2] = { it->s[sc], 0 };

            memcpy(before, it->s, sc);
            before[sc] = 0;
            fill(tx + font_width(before), ty + 14, font_width(letter), 1, rgb);
        }
        break;
    }
    }
}

/* Paint these rectangles (x, y, w, h on the screen) with what is listed
   for them, as far as the window is visible there. */
static void paint(short (*area)[4], int areas)
{
    short x, y, w, h, clip[4];
    int a, i;

    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    wind_get(win, WF_FIRSTXYWH, &x, &y, &w, &h);
    while (w && h) {
        for (a = 0; a < areas; a++) {
            short x1 = area[a][0], y1 = area[a][1];
            short x2 = x1 + area[a][2] - 1, y2 = y1 + area[a][3] - 1;

            if (x1 < x) x1 = x;
            if (y1 < y) y1 = y;
            if (x2 > x + w - 1) x2 = x + w - 1;
            if (y2 > y + h - 1) y2 = y + h - 1;
            if (x1 > x2 || y1 > y2) continue;
            clip[0] = x1; clip[1] = y1; clip[2] = x2; clip[3] = y2;
            vs_clip(vh, 1, clip);
            clipping = clip;
            fill(x1, y1, x2 - x1 + 1, y2 - y1 + 1, table_col);
            for (i = 0; i < shown_n; i++) {
                const Item *it = &shown[i];
                int ix = work.x + it->x, iy = work.y + it->y;
                if (ix <= x2 && ix + it->w > x1 && iy <= y2 && iy + it->h > y1)
                    draw_item(it);
            }
            vs_clip(vh, 0, clip);
        }
        wind_get(win, WF_NEXTXYWH, &x, &y, &w, &h);
    }
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
}

static int same(const Item *a, const Item *b)
{
    return a->x == b->x && a->y == b->y && a->type == b->type &&
           a->value == b->value && a->w == b->w && a->h == b->h &&
           !strcmp(a->s, b->s);
}

static short damage[2 * MAX_ITEMS][4];
static int damaged;

static void harm(const Item *it)
{
    damage[damaged][0] = work.x + it->x;
    damage[damaged][1] = work.y + it->y;
    damage[damaged][2] = it->w;
    damage[damaged++][3] = it->h;
}

/* Bring the window up to date with the table; "all": repaint all of it. */
static void show(int all)
{
    static char kept[MAX_ITEMS];
    Item *old = shown;
    int old_n = shown_n, i, j, k, at_old = 0;

    if (!opened || !dealt) return;
    next = old == items[0] ? items[1] : items[0];
    next_n = 0;
    put_across();
    put_side(1, work.w - SIDE + 4);
    put_side(3, 4);
    put_pile();
    put_mine();
    put_wall();
    make_buttons();
    fit_buttons();
    for (i = 0; i < buttons; i++) {
        Box b = button[i].box;
        put(I_BUTTON, b.x - GROW, b.y - GROW, b.w + 2 * GROW, b.h + 2 * GROW,
            button[i].obj, button_text(button[i].obj));
    }
    put_text(buttons                                    /* beside the buttons */
             ? button[buttons-1].box.x + button[buttons-1].box.w + 10
             : SIDE + 4 + dx, button_y + 3, status);

    /* what is new, and what is gone */
    memset(kept, 0, old_n);
    damaged = 0;
    for (i = 0; i < next_n; i++) {
        for (k = 0; k < old_n; k++) {   /* usually the next one along */
            j = at_old + k;
            if (j >= old_n) j -= old_n;
            if (!kept[j] && same(&next[i], &old[j])) break;
        }
        if (k < old_n) {
            kept[j] = 1;
            at_old = j + 1 < old_n ? j + 1 : 0;
        } else
            harm(&next[i]);
    }
    for (j = 0; j < old_n; j++)
        if (!kept[j]) harm(&old[j]);
    shown = next;
    shown_n = next_n;
    if (all) {
        short a[1][4] = { { work.x, work.y, work.w, work.h } };
        paint(a, 1);
    } else if (damaged)
        paint(damage, damaged);
}

static void update(void) { show(0); }

/* the AES asks for part of the window again */
static void redraw(const short *area)
{
    short a[1][4];

    memcpy(a[0], area, sizeof a[0]);
    if (opened) paint(a, 1);
}

void score_done(void) { panel = 0; }

/* ---- events ----------------------------------------------------------- */

/* Before going back to the desktop after Control+Q: wait until Control is
   released, or the desktop of TOS 2.x-4.x opens drive Q. */
static void quit(void)
{
    short d, ks, key, ev, n;

    for (n = 0; n < 150; n++) {
        ev = evnt_multi(MU_KEYBD | MU_TIMER, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                        0, 0, 0, 0, NULL, 20, &d, &d, &d, &ks, &key, &d);
        graf_mkstate(&d, &d, &d, &ks);
        if (!(ev & MU_KEYBD) && !(ks & K_CTRL)) break;
    }
    exit(0);
}

/* the smallest and the given window size, and the layout that goes with it */
/* the work area a tile size needs */
static int need_w(const Look *l) { return 2 * (4 * (l->w + 1) + 4) + 16 * l->w; }
static int need_h(const Look *l)
{
    int h = ch + 4 + l->h + 5 * (l->h + 1) + (l->h + 5) + 33 + (l->h + 5);
    return l == looks ? WORK_H : h;
}

static void min_size(short *w, short *h)
{
    short d;
    wind_calc(WC_BORDER, kind, 0, 0, WORK_W, WORK_H, &d, &d, w, h);
}

static void set_layout(void)
{
    wind_get(win, WF_WORKXYWH, &work.x, &work.y, &work.w, &work.h);
    const Look *l = &looks[LOOKS - 1];

    while (l > looks && (work.w < need_w(l) || work.h < need_h(l))) l--;
    look = l;
    dx = work.w > need_w(l) ? (work.w - need_w(l)) / 2 : 0;
    hand_y = work.h - th - 5;
    button_y = hand_y - 33;
    sets_y = button_y - th - 5;

    /* the discards, and whether the side hands can stand beside them */
    {
        int top = ch + th + 2, height = sets_y - top;
        int left = SIDE + dx, width = 16 * tw;

        pile_rows = height / (th + 1);
        upright = pile_rows >= 7;       /* then 12 columns are enough */
        if (upright) {
            left += th + 6;
            width -= 2 * (th + 6);
        }
        pile_cols = pile_rows * 12 >= 80 ? 12 : 16;
        if (pile_cols * tw > width) pile_cols = width / tw;
        pile_x = left + (width - pile_cols * tw) / 2;
        pile_y = top + (height - pile_rows * (th + 1)) / 2;
    }
}

static void place(int x, int y, int w, int h)
{
    short ow = work.w, oh = work.h, mw, mh;

    min_size(&mw, &mh);
    if (w < mw) w = mw;
    if (h < mh) h = mh;
    wind_set(win, WF_CURRXYWH, x, y, w, h);
    set_layout();
    if (work.w != ow || work.h != oh) show(1);
}

static void toggle_full(void)
{
    short x, y, w, h;

    if (kind == FIXED) return;
    if (!full) {
        wind_get(win, WF_CURRXYWH, &cfg.x, &cfg.y, &cfg.w, &cfg.h);
        full = 1;
        place(desk.x, desk.y, desk.w, desk.h);
    } else {
        full = 0;
        x = cfg.x; y = cfg.y; w = cfg.w; h = cfg.h;
        place(x, y, w, h);
    }
}

static void new_game(void)
{
    if (dealt && !over && alert(AL_NEWGAME, 2, 2) != 1) return;
    longjmp(restart, 1);
}

static void menu_item(int item)
{
    switch (item) {
    case MI_ABOUT: dlg_about(); break;
    case MI_NEW: new_game(); break;
    case MI_OPTIONS: dlg_options(); break;
    case MI_QUIT: quit(); break;
    }
}

static void act(int action, int arg)
{
    switch (action) {
    case A_PASS: human_pass(); break;
    case A_CHOW: human_claim_chow(arg == 0 ? Lower : arg == 1 ? Middle : Upper); break;
    case A_PUNG: human_claim_pung(); break;
    case A_KONG: human_claim_kong(); break;
    case A_OWNKONG: human_kong(prompt.own_kong[arg]); break;
    case A_MAHJONG: human_mahjong(); break;
    }
    selected = -1;
    update();
}

static void discard(int i)
{
    Tile t = hand[i];
    if (is_special(t)) return;
    selected = -1;
    drawn = HiddenTile;
    human_discard(t);
    update();
}

/* the first button with this action, if it is on show */
static int press(int action)
{
    int i;
    for (i = 0; i < buttons; i++)
        if (button[i].action == action) {
            act(action, button[i].arg);
            return 1;
        }
    return 0;
}

static void key(int code)
{
    int ascii = code & 0xff, scan = (code >> 8) & 0xff;

    if (ascii == KEY_QUIT) quit();
    if (ascii == KEY_NEW) { new_game(); return; }
    if (ascii == KEY_OPTIONS) { dlg_options(); return; }
    if (panel) {
        if (ascii == '\r' || ascii == ' ') { score_close(); panel = 0; }
        return;
    }
    if (scan == 0x4b || scan == 0x4d) {         /* cursor left and right */
        if (prompt.ask != ASK_TURN || !hand_n) return;
        if (selected < 0) selected = hand_n - 1;
        else selected = (selected + (scan == 0x4b ? hand_n - 1 : 1)) % hand_n;
        update();
        return;
    }
    switch (ascii) {
    case '\r':
        if (prompt.ask == ASK_TURN && selected >= 0) discard(selected);
        break;
    case 'p': case 'P': press(A_PASS); break;
    case 'c': case 'C': press(A_CHOW); break;
    case 'u': case 'U': press(A_PUNG); break;
    case 'k': case 'K': if (!press(A_KONG)) press(A_OWNKONG); break;
    case 'm': case 'M': press(A_MAHJONG); break;
    }
}

/* Follow the mouse while a button is held; true if let go over it. */
static int track(int obj, Box b)
{
    short area[4] = { work.x + b.x - GROW, work.y + b.y - GROW,
                      b.w + 2 * GROW, b.h + 2 * GROW };
    short mx, my, mb, ks;
    int inside;

    wind_update(BEG_UPDATE);
    wind_update(BEG_MCTRL);
    do {
        graf_mkstate(&mx, &my, &mb, &ks);
        inside = mx >= work.x + b.x && mx < work.x + b.x + b.w &&
                 my >= work.y + b.y && my < work.y + b.y + b.h;
        if ((mb & 1) && inside != (pressed == obj)) {
            pressed = inside ? obj : -1;
            redraw(area);
        }
        evnt_timer(20);
    } while (mb & 1);
    if (pressed >= 0) {
        pressed = -1;
        redraw(area);
    }
    wind_update(END_MCTRL);
    wind_update(END_UPDATE);
    return inside;
}

static void click(int mx, int my)
{
    int i, x = mx - work.x, y = my - work.y;

    if (panel) {                        /* the game waits for the sheet */
        score_top();
        return;
    }
    for (i = 0; i < buttons; i++) {
        Box b = button[i].box;
        if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
            int action = button[i].action, arg = button[i].arg;
            if (track(button[i].obj, b)) act(action, arg);
            return;
        }
    }
    if (prompt.ask != ASK_TURN || y < hand_y - 8 || y >= hand_y + th) return;
    for (i = 0; i < hand_n; i++)
        if (x >= hand_x(i) && x < hand_x(i) + tw) {
            if (i == selected) discard(i);      /* second click throws it */
            else { selected = i; update(); }
            return;
        }
}

static void message(short *msg)
{
    switch (msg[0]) {
    case MN_SELECTED:
        menu_item(msg[4]);
        menu_done(msg[3]);
        break;
    case WM_REDRAW: if (msg[3] == win) redraw(msg + 4); break;
    case WM_TOPPED: wind_set(msg[3], WF_TOP, 0, 0, 0, 0); break;
    case WM_CLOSED: if (msg[3] == win) quit(); break;
    case AP_TERM: quit(); break;
    case WM_MOVED:
    case WM_SIZED:
        if (msg[3] != win) break;
        full = 0;
        place(msg[4], msg[5], msg[6], msg[7]);
        break;
    case WM_FULLED: if (msg[3] == win) toggle_full(); break;
    }
}

void mdial_messages(short *msg)
{
    if (msg[0] == WM_REDRAW || msg[0] == WM_MOVED || msg[0] == WM_SIZED)
        if (!message_wdial(msg)) message(msg);
}

/* Handle what is waiting, for at most `ms` milliseconds (at least once). */
static void events(long ms)
{
    short msg[8], mx, my, mb, ks, kc, br, ev;

    ev = evnt_multi(MU_MESAG | MU_BUTTON | MU_KEYBD | MU_TIMER, 2, 1, 1,
                    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, msg,
                    (unsigned long)ms, &mx, &my, &mb, &ks, &kc, &br);
    if ((ev & MU_MESAG) && !message_wdial(msg))
        message(msg);
    if (ev & MU_BUTTON) {
        if (!click_wdial(br, mx, my, ks, mb)) {
            click(mx, my);
            evnt_button(1, 1, 0, &mx, &my, &mb, &ks);   /* wait for release */
        }
    }
    if ((ev & MU_KEYBD) && !key_wdial(kc, ks)) {
        key(kc);
    }
}

static void pause_ms(long ms)
{
    clock_t end = clock() + ms * CLOCKS_PER_SEC / 1000;
    do events(20); while (clock() < end);
}

/* ---- what the game tells us ------------------------------------------ */

static const char *name_of(int id)
{
    int s;
    for (s = 0; s < NUM_SEATS; s++)
        if (human_game()->players[s]->id == id)
            return human_game()->players[s]->name;
    return "?";
}

static void result_line(const char *s)
{
    if (result_n < SCORE_LINES) {
        strncpy(result[result_n], s, SCORE_CHARS);
        result[result_n++][SCORE_CHARS] = 0;
    }
}

/* the winner's score sheet, kept until the settlement */
static char sheet[1200];
static int winner;

static void show_result(const CMsgSettlementMsg *m)
{
    const char *p, *e;
    char s[SCORE_CHARS + 8];
    int rel, seat;

    result_n = 0;
    if (m) {
        sprintf(s, "%s: Mah-Jong!", name_of(winner));
        result_line(s);
        for (p = sheet; *p && result_n < SCORE_LINES - 5; p = *e ? e + 1 : e) {
            e = strchr(p, '\n');
            if (!e) e = p + strlen(p);
            sprintf(s, "  %.*s", (int)(e - p > SCORE_CHARS - 2
                                       ? SCORE_CHARS - 2 : e - p), p);
            result_line(s);
        }
    } else
        result_line("The wall is used up: a drawn hand.");
    result_line("");
    for (rel = 0; rel < 4; rel++) {
        PlayerP q = at(rel);
        seat = (human_seat() + rel) % NUM_SEATS;
        if (m) {
            int d = seat == 0 ? m->east : seat == 1 ? m->south
                  : seat == 2 ? m->west : m->north;
            sprintf(s, "%-8s %+6d   total %6d", q->name, d, q->cumulative_score);
        } else
            sprintf(s, "%-8s total %6d", q->name, q->cumulative_score);
        result_line(s);
    }
    panel = 1;
    score_show(result, result_n);
    update();
    while (panel) {
        events(50);
        if (demo) { pause_ms(3000); score_close(); panel = 0; }
    }
}

void ui_message(const CMsgMsg *m)
{
    int me = human_player()->id, id = 0, wait = 0;
    const char *what = NULL;

    switch (m->type) {
    case CMsgNewHand:
        dealt = 1;
        piled = 0;
        drawn = HiddenTile;
        selected = -1;
        sheet[0] = 0;
        status[0] = 0;
        break;
    case CMsgPlayerDraws:
        if (((const CMsgPlayerDrawsMsg *)m)->id == me)
            drawn = ((const CMsgPlayerDrawsMsg *)m)->tile;
        break;
    case CMsgPlayerDrawsLoose:
        if (((const CMsgPlayerDrawsLooseMsg *)m)->id == me)
            drawn = ((const CMsgPlayerDrawsLooseMsg *)m)->tile;
        break;
    case CMsgPlayerDiscards: {
        const CMsgPlayerDiscardsMsg *d = (const CMsgPlayerDiscardsMsg *)m;
        if (piled < 140) { pile[piled].id = d->id; pile[piled++].tile = d->tile; }
        sprintf(status, "%s discards.", name_of(d->id));
        if (d->id == me) drawn = HiddenTile;
        else wait = 1;
        break;
    }
    case CMsgPlayerChows: id = ((const CMsgPlayerChowsMsg *)m)->id; what = "Chow"; break;
    case CMsgPlayerPungs: id = ((const CMsgPlayerPungsMsg *)m)->id; what = "Pung"; break;
    case CMsgPlayerKongs: id = ((const CMsgPlayerKongsMsg *)m)->id; what = "Kong"; break;
    case CMsgPlayerPairs: id = ((const CMsgPlayerPairsMsg *)m)->id; what = "Pair"; break;
    case CMsgPlayerMahJongs:
        winner = ((const CMsgPlayerMahJongsMsg *)m)->id;
        sprintf(status, "%s: Mah-Jong!", name_of(winner));
        wait = 2;
        break;
    case CMsgHandScore:
        if (((const CMsgHandScoreMsg *)m)->id == winner)
            strncpy(sheet, ((const CMsgHandScoreMsg *)m)->explanation,
                    sizeof sheet - 1);
        break;
    case CMsgSettlement:
        show_result((const CMsgSettlementMsg *)m);
        return;
    case CMsgWashOut:
        show_result(NULL);
        return;
    case CMsgGameOver:
        result_n = 0;
        result_line("Game over.");
        result_line("");
        for (id = 0; id < 4; id++) {
            char s[64];
            sprintf(s, "%-8s %6d", at(id)->name, at(id)->cumulative_score);
            result_line(s);
        }
        panel = 1;
        over = 1;
        score_show(result, result_n);
        update();
        while (panel && !demo) events(50);
        if (demo) return;
        strcpy(status, "Game over. Control+N starts a new one.");
        update();
        for (;;) events(50);            /* until New game or Quit */
    case CMsgError:
        sprintf(status, "%.70s", ((const CMsgErrorMsg *)m)->error);
        break;
    default:
        return;                 /* nothing to see */
    }
    if (what) {                 /* a discard was claimed */
        if (piled) piled--;
        sprintf(status, "%s: %s!", name_of(id), what);
        wait = 2;
    }
    sort_hand();
    update();
    if (wait) pause_ms(wait * (demo ? 100 : 450));
}

void ui_idle(void)
{
    if (opened) events(0);
}

void ui_wait(void)
{
    sort_hand();
    if (prompt.ask == ASK_TURN) {
        strcpy(status, "Your turn: click a tile twice to discard.");
        if (selected < 0) selected = drawn != HiddenTile ? hand_n - 1 : -1;
    } else
        sprintf(status, "%s discarded. Claim it?",
                piled ? name_of(pile[piled-1].id) : "Somebody");
    update();
    while (prompt.ask) {
        events(50);
        if (demo && prompt.ask) {
            pause_ms(200);
            if (prompt.can_mahjong) human_mahjong();
            else if (prompt.ask == ASK_CLAIM) human_pass();
            else discard(hand_n - 1);
        }
    }
    status[0] = 0;
}

/* ---- start and end ---------------------------------------------------- */

static void shutdown_gem(void)
{
    if (opened) {
        if (!full) wind_get(win, WF_CURRXYWH, &cfg.x, &cfg.y, &cfg.w, &cfg.h);
        settings_save();
        wind_close(win);
        wind_delete(win);
    }
    dlg_exit();
    v_clsvwk(vh);
    exit_gem();
}

/* how light a colour is on this screen, 0..1000 */
static int brightness(int colour)
{
    short rgb[3];
    vq_color(vh, colour, 1, rgb);
    return (3 * rgb[0] + 6 * rgb[1] + rgb[2]) / 10;
}

/* A darker green for the bamboo than the pure one: with 256 colours or
   more the pen nearest to it, else the darker of the two greens.  No
   palette entry is changed. */
static int bamboo_pen(int pens)
{
    long best = 0x7fffffff;
    short rgb[3];
    int i, pen = G_GREEN;

    if (pens < 256)
        return brightness(G_LGREEN) < brightness(G_GREEN) ? G_LGREEN : G_GREEN;
    for (i = 1; i < 256; i++) {
        long r, g, b, d;

        vq_color(vh, i, 1, rgb);
        r = rgb[0]; g = rgb[1] - 400; b = rgb[2];
        d = r * r + g * g + b * b;
        if (d < best) { best = d; pen = i; }
    }
    return pen;
}

static int silent(LogLevel l, char *s) { (void)l; (void)s; return 1; }

static void option(GameOption o, int value)
{
    GameOptionEntry *e =
        game_get_option_entry_from_table(&game_default_optiontable, o, NULL);
    if (!e) return;
    if (e->type == GOTBool) e->value.optbool = value;
    else e->value.optint = value;
}

/* The server copies the default table when a game starts. */
static void apply_settings(void)
{
    option(GONumRounds, cfg.rounds);
    option(GOSevenPairs, cfg.seven);
    option(GOFlowers, cfg.flowers);
    option(GONoLimit, cfg.limit == 0);
    if (cfg.limit) option(GOScoreLimit, cfg.limit);
    bot_skill((10 - cfg.level) / 10.0);
}

/* forget the last game */
static void clear_table(void)
{
    score_close();
    piled = hand_n = buttons = panel = result_n = shown_n = 0;
    dealt = over = 0;
    selected = -1;
    drawn = HiddenTile;
    status[0] = sheet[0] = 0;
}

int main(int argc, char *argv[])
{
    static char seed[16];
    static char *args[] = { "mj-server", "--seed", seed, NULL };
    short work_in[11] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2 }, work_out[57];
    short d, mw, mh, x, y, w, h;
    int i;

    deal = (long)time(NULL) & 0x7fff;
    for (i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-a") || !strcmp(argv[i], "-A")) demo = 1;
        else deal = atol(argv[i]);
    init_app("mahjong.rsc");            /* stops with an alert without it */
    aes_handle = graf_handle(&cw, &ch, &d, &d);
    vh = aes_handle;
    v_opnvwk(work_in, &vh, work_out);
    if (!vh) {
        alert(AL_NOVDI, 1, 1);
        exit_gem();
        return 1;
    }
    if (_AESnumapps != 1) menu_register(gl_apid, "  Mah-Jong");
    if (_AESversion >= 0x400) shel_write(9, 1, 0, NULL, NULL);  /* AP_TERM */
    graf_mouse(ARROW, NULL);
    if (work_out[13] >= 16) {           /* colours */
        green_pen = bamboo_pen(work_out[13]);
        turn_col = G_YELLOW;
        /* Palettes differ: colour 11 is a dark green on TOS 4, a pale
           one on ST and STE.  Take the darker green, and writing that
           can be read on it. */
        table_col = brightness(G_LGREEN) < brightness(G_GREEN)
                    ? G_LGREEN : G_GREEN;
        ink_col = brightness(table_col) < 500 ? G_WHITE : G_BLACK;
        mark_col = G_YELLOW;
        mark_ink = G_BLACK;
        side_col = G_LYELLOW;
        back_col = G_LRED;
        side_pattern = 0;
    }
    vswr_mode(vh, MD_TRANS);            /* writing keeps the background */
    vst_alignment(vh, 0, 5, &d, &d);        /* text from the top left */

    wind_get(0, WF_WORKXYWH, &desk.x, &desk.y, &desk.w, &desk.h);
    min_size(&mw, &mh);
    if (mw > desk.w || mh > desk.h) {       /* no room to resize */
        kind = FIXED;
        min_size(&mw, &mh);
    }
    if (mw > desk.w + 8 || mh > desk.h) {
        alert(AL_SCREEN, 1, 1);
        v_clsvwk(vh);
        exit_gem();
        return 1;
    }
    font_init(vh);
    dlg_init(vh);
    settings_load();
    win = wind_create(kind, desk.x, desk.y, desk.w, desk.h);
    if (win < 0) {
        alert(AL_NOWINDOW, 1, 1);
        dlg_exit();
        v_clsvwk(vh);
        exit_gem();
        return 1;
    }
    wind_set_str(win, WF_NAME, rs_str(FS_WINTITLE));
    w = cfg.w > mw ? cfg.w : mw;
    h = cfg.h > mh ? cfg.h : mh;
    if (!cfg.w && kind != FIXED) {
        const Look *l;
        short bw, bh;
        for (l = &looks[LOOKS - 1]; l > looks; l--) {
            wind_calc(WC_BORDER, kind, 0, 0, need_w(l), need_h(l),
                      &d, &d, &bw, &bh);
            if (bw <= desk.w && bh <= desk.h) { w = bw; h = bh; break; }
        }
    }
    x = cfg.w ? cfg.x : desk.x + (desk.w - w) / 2;
    y = cfg.w ? cfg.y : desk.y + (desk.h - h) / 2;
    if (x < desk.x - 8 || x >= desk.x + desk.w) x = desk.x;
    if (y < desk.y || y >= desk.y + desk.h) y = desk.y;
    wind_open(win, x, y, w, h);
    set_layout();
    opened = 1;
    atexit(shutdown_gem);

    log_msg_hook = silent;
    if (!game_save()) exit(1);
    if (setjmp(restart)) {
        game_restore();
        clear_table();
        redraw((const short *)&work);
        deal = (time(NULL) & 0x7fff) != deal ? time(NULL) & 0x7fff : deal + 1;
    }
    server_silent = 1;
    human_play = 1;
    apply_settings();
    sprintf(seed, "%ld", deal);
    srand(deal);
    return server_main(3, args);
}
