/* Test stand-in for a person: random legal answers, so that every path of
   the human seat gets used. */
#include <stdio.h>
#include <stdlib.h>
#ifdef __MINT__
#include <mint/osbind.h>
#endif
#include "human.h"
#include "core.h"

static unsigned long rnd = 1;
static int pick(int n) { rnd = rnd * 1103515245 + 12345; return (rnd >> 16) % n; }

void ui_idle(void)
{
#ifdef __MINT__
    if (Cconis() && (Cnecin() & 0xff) == 17)        /* Control+Q */
        exit(0);
#endif
}

void ui_message(const CMsgMsg *m)
{
    if (m->type == CMsgError)
        printf("error: %s\n", ((const CMsgErrorMsg *)m)->error);
    if (m->type == CMsgGameOver)
        printf("Game over (human seat)\n");
}

void ui_wait(void)
{
    PlayerP p = human_player();
    int i, n;

    if (prompt.ask == ASK_TURN) {
        if (prompt.can_mahjong) human_mahjong();
        else if (prompt.own_kongs && pick(2))
            human_kong(prompt.own_kong[pick(prompt.own_kongs)]);
        else human_discard(p->concealed[pick(p->num_concealed)]);
        return;
    }
    if (prompt.can_mahjong) { human_mahjong(); return; }
    n = pick(3);
    if (n == 0 && prompt.can_kong) human_claim_kong();
    else if (n == 1 && prompt.can_pung) human_claim_pung();
    else {
        for (i = 0; i < 3; i++)
            if (prompt.can_chow[i] && pick(2)) {
                human_claim_chow(i == 0 ? Lower : i == 1 ? Middle : Upper);
                return;
            }
        human_pass();
    }
}
