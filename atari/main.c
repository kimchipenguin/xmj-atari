/* MJCORE [-q] [-a] [seed]: four computer players play a whole game.
   -a makes seat 0 a "human" that answers at random, to test that path.
   Control+Q stops it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"
#include "human.h"

int quiet;
#ifdef __MINT__
long _stksize = 128 * 1024L;
#endif

int main(int argc, char *argv[])
{
    static char *args[] = { "mj-server", "--seed", "1", NULL };
    int i;

    for (i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-q") || !strcmp(argv[i], "-Q")) quiet = 1;
        else if (!strcmp(argv[i], "-a") || !strcmp(argv[i], "-A")) human_play = 1;
        else args[2] = argv[i];
    srand(atoi(args[2]));
    return server_main(3, args);
}
