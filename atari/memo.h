/* Cache of eval() results, included by greedy.c. */
#define MEMO_SIZE 2048                  /* power of two */

typedef struct {
    unsigned long gen;
    Tile tiles[MAX_CONCEALED];          /* sorted, padded with HiddenTile */
    double val;
    int pr;                             /* the call counted a pair */
} Memo;

static Memo memo[MEMO_SIZE];
static unsigned long memo_gen = 1;

/* Everything eval() reads besides the tiles. */
typedef struct {
    double chowness, majorness, suitness;
    double points[weight + 1];
    int suit, round, wind;
    int tilesleft[MaxTile];
} MemoContext;

static void memo_context(const strategy *strat, const double *stratpoints)
{
    static MemoContext last;
    MemoContext now;

    memset(&now, 0, sizeof now);
    now.chowness = strat->chowness;
    now.majorness = strat->majorness;
    now.suitness = strat->suitness;
    now.suit = strat->suit;
    now.round = the_game->round;
    now.wind = our_player->wind;
    memcpy(now.points, stratpoints, sizeof now.points);
    memcpy(now.tilesleft, tilesleft, sizeof now.tilesleft);
    if (memcmp(&now, &last, sizeof now)) {
        memcpy(&last, &now, sizeof now);
        memo_gen++;
    }
}

/* At most MAX_CONCEALED tiles are ever held. */
static Memo *memo_slot(const Tile *tp)
{
    unsigned short h = 0;
    int i;

    for (i = 0; i < MAX_CONCEALED && tp[i]; i++)
        h = (unsigned short)((h << 5) - h + tp[i]);
    return &memo[h & (MEMO_SIZE - 1)];
}

static int memo_same(const Memo *m, const Tile *tp)
{
    int i;

    for (i = 0; i < MAX_CONCEALED; i++) {
        if (m->tiles[i] != tp[i]) return 0;
        if (!tp[i]) break;
    }
    return 1;
}

static void memo_store(Memo *m, const Tile *tp, double val, int pr)
{
    m->gen = memo_gen;
    typedef struct { Tile t[MAX_CONCEALED]; } __attribute__((__may_alias__)) Key;
    *(Key *)(void *)m->tiles = *(const Key *)(const void *)tp;
    m->val = val;
    m->pr = pr;
}
