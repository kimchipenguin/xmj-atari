/* "New game" runs the server and the four players again in the same
   program.  Their variables, and nothing else, lie between the markers of
   gd_first.o and gd_last.o (see the link order in the Makefile), so they
   are put back to what they were before the first game.  Memory the old
   game had allocated is not returned. */
#include <stdlib.h>
#include <string.h>
#include "reset.h"

extern char gd_data_first[], gd_data_last[], gd_bss_first[], gd_bss_last[];
static char *data, *bss;

int game_save(void)
{
    data = malloc(gd_data_last - gd_data_first);
    bss = malloc(gd_bss_last - gd_bss_first);
    if (!data || !bss) return 0;
    memcpy(data, gd_data_first, gd_data_last - gd_data_first);
    memcpy(bss, gd_bss_first, gd_bss_last - gd_bss_first);
    return 1;
}

void game_restore(void)
{
    memcpy(gd_data_first, data, gd_data_last - gd_data_first);
    memcpy(gd_bss_first, bss, gd_bss_last - gd_bss_first);
}
