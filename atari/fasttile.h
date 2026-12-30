/* Forced in front of every file (-include): suit_of() and value_of()
   divide by ten, which costs a library call each time on a 68000. */
#include "tiles.h"

#define TEN(s) s,s,s,s,s,s,s,s,s,s
#define UNITS 0,1,2,3,4,5,6,7,8,9
static const unsigned char fast_suit[128] = { TEN(0), TEN(1), TEN(2), TEN(3),
    TEN(4), TEN(5), TEN(6), TEN(7), TEN(8), TEN(9), TEN(10), TEN(11),
    120/10,12,12,12,12,12,12,12 };
static const unsigned char fast_value[128] = { UNITS, UNITS, UNITS, UNITS,
    UNITS, UNITS, UNITS, UNITS, UNITS, UNITS, UNITS, UNITS,
    0,1,2,3,4,5,6,7 };
#undef TEN
#undef UNITS

#undef suit_of
#undef value_of
#define suit_of(t)  ((TileSuit)fast_suit[(t) & 127])
#define value_of(t) ((unsigned short)fast_value[(t) & 127])
