/* upstream controller.c, unchanged, with main/select/usleep redirected. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/select.h>
#include <sys/stat.h>
#include "core.h"

static int mj_select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *t);
int mj_wait(fd_set *r, int have_timeout);

#define main server_main
#define select mj_select
#define usleep(us) ((void)0)     /* no pacing: nobody is watching yet */
/* Only used to time out claims, and the computer players always answer.
   On TOS each call converts the date, several times a discard. */
#define gettimeofday(tv, tz) ((tv)->tv_sec = 0, (tv)->tv_usec = 0)
int server_silent;
#define printf(...) (server_silent ? 0 : printf(__VA_ARGS__))
#include "controller.c"

static int mj_select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *t)
{
    (void)n; (void)w;
    if (e) FD_ZERO(e);
    return mj_wait(r, t != NULL);
}
