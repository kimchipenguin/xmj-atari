/* XMJ for the Atari: server and computer players in one program. */
#ifndef CORE_H
#define CORE_H
#define NBOTS 4

int  server_main(int argc, char *argv[]);

/* bot.c: one computer player, four sets of state */
void bot_start(int n);                  /* connect to the server */
int  bot_feed(int n, char *line);       /* 0 once the bot has finished */

/* net.c: what the server's select() runs instead */
extern int quiet;
extern int server_silent;               /* no console output (GEM) */

void ui_idle(void);                     /* between two messages */
#endif
