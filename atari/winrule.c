/* upstream player.c with a quick rejection in front of
   player_can_mah_jong().  The upstream search copies the whole player
   record for every set it tries, and is mostly asked about hands that
   cannot win.  Splitting the tiles into pungs, chows and pairs by
   counting is far cheaper, and only hands that split go on to the
   upstream search, so the answers are the same. */
#define player_can_mah_jong full_can_mah_jong
#include "player.c"
#undef player_can_mah_jong

int player_can_mah_jong(PlayerP p, Tile d, MJSpecialHandFlags flags);

/* Can the tiles from `from` upwards be split, using at most `pairs` pairs? */
static int splits(signed char *count, int from, int left, int pairs)
{
    int t, ok = 0;

    if (!left) return 1;
    for (t = from; !count[t]; t++)
        ;
    if (count[t] >= 3) {
        count[t] -= 3;
        ok = splits(count, t, left - 3, pairs);
        count[t] += 3;
    }
    if (!ok && pairs && count[t] >= 2) {
        count[t] -= 2;
        ok = splits(count, t, left - 2, pairs - 1);
        count[t] += 2;
    }
    if (!ok && is_suit(t) && value_of(t) <= 7 && count[t+1] && count[t+2]) {
        count[t]--; count[t+1]--; count[t+2]--;
        ok = splits(count, t, left - 3, pairs);
        count[t]++; count[t+1]++; count[t+2]++;
    }
    return ok;
}

int player_can_mah_jong(PlayerP p, Tile d, MJSpecialHandFlags flags)
{
    static signed char count[MaxTile + 2];
    int i, n = p->num_concealed, total = n + (d != HiddenTile);

    if (pflag(p, Hidden))
        return full_can_mah_jong(p, d, flags);
    for (i = 0; i < n; i++)
        count[p->concealed[i]]++;
    if (d != HiddenTile)
        count[d]++;
    /* a winning hand has one pair, or seven where that is allowed */
    i = splits(count, 1, total, (flags & MJSevenPairs) ? 7 : 1);
    memset(count, 0, sizeof count);
    if (i)
        return full_can_mah_jong(p, d, flags);
    p->err = NULL;
    if ((n == 13 && d != HiddenTile) || (n == 14 && d == HiddenTile))
        return player_can_thirteen_wonders(p, d);
    return 0;
}
