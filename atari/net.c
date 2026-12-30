/* In-memory replacement for the sockets between server and players.
   One put_line() is one message.  Connection n has the server end
   SERVER_FD+n and the player end PLAYER_FD+n. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/select.h>
#include "sysdep.h"
#include "core.h"
#include "human.h"

#define LISTEN_FD 3
#define SERVER_FD 4
#define PLAYER_FD 16

typedef struct msg { struct msg *next; char text[1]; } Msg;
typedef struct { Msg *head, *tail; } Queue;

static Queue to_server[NBOTS], to_player[NBOTS];
static int connected, accepted, alive[NBOTS];

static void push(Queue *q, const char *s)
{
    Msg *m = malloc(sizeof(Msg) + strlen(s));
    if (!m) { fprintf(stderr, "out of memory\n"); exit(1); }
    m->next = NULL;
    strcpy(m->text, s);
    if (q->tail) q->tail->next = m; else q->head = m;
    q->tail = m;
}

/* The result stays valid until the next call, as with upstream. */
static char *pop(Queue *q)
{
    static char *last[2];
    Msg *m = q->head;
    int side = (q >= to_player && q < to_player + NBOTS);
    if (!m) return NULL;
    q->head = m->next;
    if (!q->head) q->tail = NULL;
    free(last[side]);
    last[side] = (char *)m;
    return m->text;
}

SOCKET set_up_listening_socket(const char *address)
{
    (void)address;
    return LISTEN_FD;
}

SOCKET connect_to_host(const char *address)
{
    (void)address;
    if (connected >= NBOTS) return INVALID_SOCKET;
    return PLAYER_FD + connected++;
}

SOCKET accept_new_connection(SOCKET fd)
{
    (void)fd;
    if (accepted >= connected) return INVALID_SOCKET;
    return SERVER_FD + accepted++;
}

int put_line(SOCKET fd, char *line)
{
    if (fd >= PLAYER_FD)
        push(&to_server[fd - PLAYER_FD], line);
    else if (fd >= SERVER_FD)
        push(&to_player[fd - SERVER_FD], line);
    return strlen(line);
}

char *get_line(SOCKET fd)
{
    if (fd >= PLAYER_FD) return pop(&to_player[fd - PLAYER_FD]);
    return pop(&to_server[fd - SERVER_FD]);
}

int close_socket(SOCKET s) { (void)s; return 0; }
int ignore_sigpipe(void) { return 0; }

/* Called where the server would sleep in select(): run the players until
   the server has something to read. */
int mj_wait(fd_set *r, int have_timeout)
{
    static int started, turn;
    fd_set out;
    int i, n;

    if (!started) {
        started = 1;
        for (i = 0; i < NBOTS; i++) {
            alive[i] = 1;
            bot_start(i);
        }
    }
    for (;;) {
        ui_idle();
        FD_ZERO(&out);
        n = 0;
        if (accepted < connected && FD_ISSET(LISTEN_FD, r)) {
            FD_SET(LISTEN_FD, &out);
            n++;
        }
        for (i = 0; i < accepted; i++)
            if (FD_ISSET(SERVER_FD + i, r) && to_server[i].head) {
                FD_SET(SERVER_FD + i, &out);
                n++;
            }
        if (n) { *r = out; return n; }

        for (n = 0; n < NBOTS; n++) {
            i = (turn + n) % NBOTS;
            if (alive[i] && to_player[i].head) break;
        }
        if (n == NBOTS) {
            /* A finished player reads as end of file.  The server stops at
               the first one, so only say so once all have read the end. */
            FD_ZERO(&out);
            for (i = 0; i < accepted; i++)
                if (!alive[i] && FD_ISSET(SERVER_FD + i, r)) {
                    FD_SET(SERVER_FD + i, &out);
                    n = -1;
                }
            if (n < 0) { *r = out; return 1; }
            if (prompt.ask) { ui_wait(); continue; }
            if (have_timeout) { FD_ZERO(r); return 0; }
            fprintf(stderr, "stalled: no messages left\n");
            exit(2);
        }
        turn = i + 1;
        alive[i] = bot_feed(i, pop(&to_player[i]));
    }
}
