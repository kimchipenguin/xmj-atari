/* greedy.c: upstream's computer player with a cache in eval().  It keeps one player's state in globals,
   so that state is swapped in before each message. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <setjmp.h>
#include <time.h>
#include "core.h"
#include "human.h"

/* greedy.c hands the decisions of a human seat to these */
static int bot_human;
#include "human.h"
static Prompt asked;                    /* the last question to the human */
static void human_offer(void);
static void human_turn(void);

static jmp_buf finished;
static void bot_exit(int code);

#define main      greedy_main          /* never called */
#define exit(c)   bot_exit(c)
#define the_game  bot_the_game
#define our_id    bot_our_id
#define our_player bot_our_player
#define our_seat  bot_our_seat
#include "greedy.c"          /* the local copy, with the faster eval */
#undef exit

static void bot_exit(int code) { (void)code; longjmp(finished, 1); }

typedef struct {
    Game *game;
    int id, strategy_chosen;
    PlayerP player;
    seats seat;
    strategy strat;
    int tilesleft[MaxTile], rightdiscs[MaxTile];
} Bot;

static Bot bots[NBOTS];
static int current = -1;

#define SWAP(dir) \
    dir(b->game, bot_the_game); dir(b->id, bot_our_id); \
    dir(b->strategy_chosen, strategy_chosen); dir(b->player, bot_our_player); \
    dir(b->seat, bot_our_seat); dir(b->strat, curstrat)
#define SAVE(slot, global) slot = global
#define LOAD(slot, global) global = slot

static void bot_switch(int n)
{
    Bot *b;
    bot_human = human_play && n == 0;
    if (n == current) return;
    if (current >= 0) {
        b = &bots[current];
        SWAP(SAVE);
        memcpy(b->tilesleft, tilesleft, sizeof tilesleft);
        memcpy(b->rightdiscs, rightdiscs, sizeof rightdiscs);
    }
    b = &bots[n];
    SWAP(LOAD);
    memcpy(tilesleft, b->tilesleft, sizeof tilesleft);
    memcpy(rightdiscs, b->rightdiscs, sizeof rightdiscs);
    current = n;
}

void bot_start(int n)
{
    static char name[NBOTS][8];
    static const char *const seat[] = { "You", "Right", "Across", "Left" };
    bot_switch(n);
    debugf = stderr;
    if (human_play) strcpy(name[n], seat[n]);
    else sprintf(name[n], "Bot%d", n + 1);
    bot_the_game = client_init(":5000");
    client_connect(bot_the_game, 0, name[n]);
}

/* What happens at the table, as the first player is told it. */
static void report(const char *line)
{
    static const char *show[] = { "NewHand ", "PlayerDiscards ", "PlayerChows ",
        "PlayerPungs ", "PlayerKongs ", "PlayerDeclaresClosedKong ",
        "PlayerMahJongs ", "WashOut", "HandScore ", "Settlement ", "GameOver",
        "Error ", NULL };
    static clock_t start;
    static int hands, discards;
    int i;

    for (i = 0; show[i]; i++)
        if (!strncmp(line, show[i], strlen(show[i]))) break;
    if (!show[i]) return;
    if (i == 0) { hands++; if (hands == 1) start = clock(); }
    if (i == 1) discards++;
    if (!quiet) fputs(line, stdout);
    if (i == 0 || !strncmp(line, "GameOver", 8))
        printf("== hand %d, %d discards, %ld s\n", hands, discards,
               (long)((clock() - start) / CLOCKS_PER_SEC));
    fflush(stdout);
}

int bot_feed(int n, char *line)
{
    CMsgMsg *m;

    bot_switch(n);
    if (n == 0 && !human_play) report(line);
    m = n == 0 && human_play ? decode_cmsg(line) : NULL;
    if (setjmp(finished)) {
        if (m) { ui_message(m); cmsg_deepfree(m); }
        return 0;
    }
    despatch_line(line);
    if (m) {
        if (m->type == CMsgError && asked.ask)
            prompt = asked;             /* refused: ask again */
        ui_message(m);
        cmsg_deepfree(m);
    }
    return 1;
}

/* how much the computer players are allowed to misjudge (0 = not at all) */
void bot_skill(double r) { randomness = r; }

/* ---- the human's seat ------------------------------------------------ */

int human_play;
Prompt prompt;

Game *human_game(void) { bot_switch(0); return bot_the_game; }
PlayerP human_player(void) { bot_switch(0); return bot_our_player; }
seats human_seat(void) { bot_switch(0); return bot_our_seat; }

static MJSpecialHandFlags hand_flags(void)
{
    return game_get_option_value(bot_the_game, GOSevenPairs, NULL).optbool
        ? MJSevenPairs : 0;
}

static void answer(void *m)
{
    bot_switch(0);
    client_send_packet(bot_the_game, (PMsgMsg *)m);
    prompt.ask = ASK_NOTHING;
}

/* Somebody discarded, or is making a kong that could be robbed. */
static void human_offer(void)
{
    Game *g = bot_the_game;
    PlayerP p = bot_our_player;
    int robbing = g->state == Discarding || g->state == DeclaringSpecials;
    Player copy;
    int i;

    memset(&prompt, 0, sizeof prompt);
    prompt.can_mahjong = player_can_mah_jong(p, g->tile, hand_flags());
    if (!robbing) {
        prompt.can_pung = player_can_pung(p, g->tile);
        prompt.can_kong = player_can_kong(p, g->tile);
        if (is_suit(g->tile) && bot_our_seat == (g->player + 1) % NUM_SEATS)
            for (i = 0; i < 3; i++) {
                copy_player(&copy, p);
                prompt.can_chow[i] = player_chows(&copy, g->tile,
                    i == 0 ? Lower : i == 1 ? Middle : Upper);
            }
    }
    prompt.ask = ASK_CLAIM;
    asked = prompt;
    if (!(prompt.can_mahjong || prompt.can_pung || prompt.can_kong ||
          prompt.can_chow[0] || prompt.can_chow[1] || prompt.can_chow[2]))
        human_pass();
}

static void human_turn(void)
{
    Game *g = bot_the_game;
    PlayerP p = bot_our_player;
    int i;

    memset(&prompt, 0, sizeof prompt);
    prompt.can_mahjong = player_can_mah_jong(p, HiddenTile, hand_flags());
    if (g->whence != FromDiscard) {
        for (i = 0; i < p->num_concealed && prompt.own_kongs < 8; i++) {
            Tile t = p->concealed[i];
            if (player_can_declare_closed_kong(p, t) &&
                (!prompt.own_kongs || prompt.own_kong[prompt.own_kongs-1] != t))
                prompt.own_kong[prompt.own_kongs++] = t;
        }
        for (i = 0; i < MAX_TILESETS && prompt.own_kongs < 8; i++)
            if (p->tilesets[i].type == Pung &&
                player_can_add_to_pung(p, p->tilesets[i].tile))
                prompt.own_kong[prompt.own_kongs++] = p->tilesets[i].tile;
    }
    prompt.ask = ASK_TURN;
    asked = prompt;
}

void human_discard(Tile t)
{
    PMsgDiscardMsg m;
    m.type = PMsgDiscard;
    m.tile = t;
    m.calling = 0;
    answer(&m);
}

void human_mahjong(void)
{
    PMsgMahJongMsg m;
    m.type = PMsgMahJong;
    m.discard = prompt.ask == ASK_CLAIM ? human_game()->serial : 0;
    answer(&m);
}

void human_kong(Tile t)
{
    PlayerP p = human_player();
    if (player_can_declare_closed_kong(p, t)) {
        PMsgDeclareClosedKongMsg m;
        m.type = PMsgDeclareClosedKong;
        m.tile = t;
        answer(&m);
    } else {
        PMsgAddToPungMsg m;
        m.type = PMsgAddToPung;
        m.tile = t;
        answer(&m);
    }
}

void human_claim_pung(void)
{
    PMsgPungMsg m;
    m.type = PMsgPung;
    m.discard = human_game()->serial;
    answer(&m);
}

void human_claim_kong(void)
{
    PMsgKongMsg m;
    m.type = PMsgKong;
    m.discard = human_game()->serial;
    answer(&m);
}

void human_claim_chow(ChowPosition c)
{
    PMsgChowMsg m;
    m.type = PMsgChow;
    m.discard = human_game()->serial;
    m.cpos = c;
    answer(&m);
}

void human_pass(void)
{
    PMsgNoClaimMsg m;
    m.type = PMsgNoClaim;
    m.discard = human_game()->serial;
    answer(&m);
}
