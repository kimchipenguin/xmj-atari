/* The human's seat.  bot.c runs it like a computer player, so dealing,
   flowers, scoring declarations and the protocol are handled for us; only
   the real decisions come here.  A user interface provides ui_*(). */
#ifndef HUMAN_H
#define HUMAN_H
#include "game.h"
#include "protocol.h"

typedef enum { ASK_NOTHING, ASK_TURN, ASK_CLAIM } Ask;

typedef struct {
    Ask ask;
    int can_mahjong, can_pung, can_kong;
    int can_chow[3];                  /* Lower, Middle, Upper */
    Tile own_kong[8];                 /* kongs that may be declared in turn */
    int own_kongs;
} Prompt;

extern int human_play;                /* seat 0 is a person */
extern Prompt prompt;

Game *human_game(void);               /* the table as seat 0 knows it */
PlayerP human_player(void);
seats human_seat(void);

/* answers to the prompt */
void human_discard(Tile t);
void human_mahjong(void);
void human_kong(Tile t);              /* own turn: one of own_kong[] */
void human_claim_pung(void);
void human_claim_kong(void);
void human_claim_chow(ChowPosition c);
void human_pass(void);

/* to be provided by the interface */
void ui_message(const CMsgMsg *m);    /* after the table has been updated */
void ui_wait(void);                   /* returns once prompt is answered */
#endif
