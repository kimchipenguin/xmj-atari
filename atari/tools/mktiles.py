"""Make tiles_art.h: one-bit layers per VDI colour, so that vrt_cpyfm()
draws the tiles on any screen depth, in three sizes.

    mktiles.py <upstream/tiles-v1> <tiles_art.h> [preview.png]

Size 0 (25x35) is upstream's art, trimmed to leave a border.  Sizes 1 and 2
are for larger screens: circles and bamboo are drawn anew at that size, the
characters, honours, flowers and the bird are enlarged smoothly from
upstream's art.  The art is GPL / public domain, see the README there."""
import math, re, struct, sys, zlib
from collections import Counter

src, out = sys.argv[1], sys.argv[2]
# layers: black, red, green, blue, yellow (VDI colours 1, 2, 3, 4, 6)
COLOURS = {'#000000': 0, '#B00000': 1, '#FF0000': 1, '#063A30': 2,
           '#002065': 3, '#002060': 3, '#948D13': 4,
           '#EAEAEA': None, '#FFFFFF': None, 'None': None}
W, H, LAYERS = 25, 35, 5
# tile width, height, thickness of the drawn side edge, art width, height
LOOKS = [(25, 35, 0, 21, 31), (37, 52, 3, 30, 45), (50, 70, 4, 42, 62)]
# tile value (suit*10 + rank) -> file name
NAMES = {0: 'XX'}
for suit, letter in ((1, 'B'), (2, 'C'), (3, 'D'), (6, 'F'), (7, 'S')):
    for v in range(1, 10 if suit < 4 else 5):
        NAMES[suit * 10 + v] = f'{v}{letter}'
NAMES.update({41: 'EW', 42: 'SW', 43: 'WW', 44: 'NW',
              51: 'RD', 52: 'WD', 53: 'GD'})


def load(name):
    strings = re.findall(r'"([^"]*)"', open(f'{src}/{name}.xpm').read())
    w, h, n, cpp = map(int, strings[0].split()[:4])
    assert (w, h, cpp) == (W, H, 1), (name, w, h)
    colour = {s[0]: COLOURS[s[1:].split()[1]] for s in strings[1:1 + n]}
    return [[colour[c] for c in row] for row in strings[1 + n:1 + n + H]]


def shrink(lines, want):
    """Drop lines of pixels, a mirrored pair at a time (symmetry stays),
    choosing those most like a neighbour: that keeps the gaps."""
    lines = list(lines)
    while len(lines) > want:
        def cost(i):
            return min(sum(a != b for a, b in zip(lines[i], lines[j]))
                       for j in (i - 1, i + 1) if 0 <= j < len(lines))
        n = len(lines)
        i = min(range(n // 2), key=lambda i: (cost(i) + cost(n - 1 - i), i))
        del lines[n - 1 - i]
        del lines[i]
    return lines


def small(pic):
    pic = shrink(pic, LOOKS[0][4])                                  # rows
    return list(zip(*shrink(list(zip(*pic)), LOOKS[0][3])))         # columns


def scale3x(p):
    h, w = len(p), len(p[0])
    out = [[None] * (3 * w) for _ in range(3 * h)]
    at = lambda x, y: p[min(max(y, 0), h - 1)][min(max(x, 0), w - 1)]
    for y in range(h):
        for x in range(w):
            A, B, C = at(x - 1, y - 1), at(x, y - 1), at(x + 1, y - 1)
            D, E, F = at(x - 1, y), at(x, y), at(x + 1, y)
            G, Hh, I = at(x - 1, y + 1), at(x, y + 1), at(x + 1, y + 1)
            e = [E] * 9
            if B != Hh and D != F:
                e[0] = D if D == B else E
                e[1] = B if (D == B and E != C) or (B == F and E != A) else E
                e[2] = F if B == F else E
                e[3] = D if (D == B and E != G) or (D == Hh and E != A) else E
                e[5] = F if (B == F and E != I) or (Hh == F and E != C) else E
                e[6] = D if D == Hh else E
                e[7] = Hh if (D == Hh and E != I) or (Hh == F and E != G) else E
                e[8] = F if Hh == F else E
            for k in range(9):
                out[3 * y + k // 3][3 * x + k % 3] = e[k]
    return out


def enlarge(pic, aw, ah):
    big = scale3x(pic)
    bw, bh = len(big[0]), len(big)
    res = []
    for y in range(ah):
        row = []
        for x in range(aw):
            seen = Counter()
            n = 0
            for j in range(4):
                for i in range(4):
                    c = big[int((y + (j + .5) / 4) * bh / ah)][int((x + (i + .5) / 4) * bw / aw)]
                    n += 1
                    if c is not None:
                        seen[c] += 1
            row.append(seen.most_common(1)[0][0] if sum(seen.values()) >= .45 * n else None)
        res.append(row)
    return res


def ink(pic, u, v, ru, rv):
    """upstream's colour around (u, v), both 0..1"""
    seen = Counter(pic[y][x] for y in range(H) for x in range(W)
                   if pic[y][x] is not None
                   and abs((x + .5) / W - u) <= ru and abs((y + .5) / H - v) <= rv)
    return seen.most_common(1)[0][0] if seen else 2


ROW2, ROW3 = (.25, .75), (.17, .5, .83)
CIRCLES = {
    2: (.23, [(.5, .25), (.5, .75)]),
    3: (.19, [(.2, .17), (.5, .5), (.8, .83)]),
    4: (.22, [(u, v) for u in (.26, .74) for v in (.23, .77)]),
    5: (.2, [(u, v) for u in (.23, .77) for v in (.19, .81)] + [(.5, .5)]),
    6: (.2, [(.27, .17), (.73, .17)] + [(u, v) for u in (.27, .73) for v in (.57, .83)]),
    7: (.155, [(.18, .09), (.5, .2), (.82, .31)] + [(u, v) for u in (.29, .71) for v in (.58, .84)]),
    8: (.17, [(u, v) for u in (.29, .71) for v in (.13, .375, .625, .87)]),
    9: (.145, [(u, v) for u in (.17, .5, .83) for v in ROW3]),
}
BAMBOO = {      # sticks as (u0, v0, u1, v1)
    2: [(.5, v - .19, .5, v + .19) for v in ROW2],
    3: [(.5, .06, .5, .44)] + [(u, .56, u, .94) for u in (.25, .75)],
    4: [(u, v - .19, u, v + .19) for u in (.27, .73) for v in ROW2],
    5: [(u, v - .19, u, v + .19) for u in (.18, .82) for v in ROW2] + [(.5, .31, .5, .69)],
    6: [(u, v - .19, u, v + .19) for u in (.18, .5, .82) for v in ROW2],
    7: [(.5, .05, .5, .29)] + [(u, v - .13, u, v + .13) for u in (.18, .5, .82) for v in (.52, .84)],
    8: [(u, v - .19, u, v + .19) for u in (.12, .88) for v in ROW2]
       + [(.29, .08, .46, .38), (.71, .08, .54, .38), (.46, .62, .29, .92), (.54, .62, .71, .92)],
    9: [(u, v - .13, u, v + .13) for u in (.18, .5, .82) for v in ROW3],
}


def circle(put, aw, ah, cx, cy, r, col, core):
    """a ring, a gap, and a disc in the middle"""
    ring = max(2.0, r * .28)
    for y in range(ah):
        for x in range(aw):
            d = math.hypot(x + .5 - cx, y + .5 - cy)
            if d <= r:
                if d > r - ring:
                    put(x, y, col)
                elif d <= r * .42:
                    put(x, y, core)


def rose(put, aw, ah, col, core):
    """the one circle: rings and a wheel of beads"""
    cx, cy, r = aw / 2, ah / 2, aw * .48
    for y in range(ah):
        for x in range(aw):
            px, py = x + .5 - cx, y + .5 - cy
            d, a = math.hypot(px, py), math.atan2(py, px)
            if d > r:
                continue
            if d > r * .86 or (r * .40 < d < r * .50):
                put(x, y, col)
            elif r * .54 < d < r * .82 and math.cos(a * 12) > -.1:
                put(x, y, 2)
            elif d < r * .30:
                put(x, y, core)


def stick(put, aw, ah, seg, col):
    """a length of bamboo: three joints and a light line down the middle"""
    x0, y0, x1, y1 = seg[0] * aw, seg[1] * ah, seg[2] * aw, seg[3] * ah
    length = math.hypot(x1 - x0, y1 - y0)
    ux, uy = (x1 - x0) / length, (y1 - y0) / length
    half = aw * .09
    joint = max(1.0, aw * .04)
    for y in range(ah):
        for x in range(aw):
            px, py = x + .5 - x0, y + .5 - y0
            t, side = px * ux + py * uy, px * -uy + py * ux
            if t < 0 or t > length:
                continue
            node = min(t, abs(t - length / 2), length - t) <= joint
            if node:
                if abs(side) <= half * 1.3:
                    put(x, y, col)
            elif abs(side) <= half * .85 and not 0 <= side < 1:   # a light line
                put(x, y, col)


def large(name, pic, aw, ah):
    v, suit = name[0], name[1:]
    if suit not in ('B', 'D') or not v.isdigit() or name == '1B':
        return enlarge(pic, aw, ah)
    res = [[None] * aw for _ in range(ah)]

    def put(x, y, c):
        res[y][x] = c
    v = int(v)
    if suit == 'D' and v == 1:
        rose(put, aw, ah, ink(pic, .5, .25, .5, .1), 1)
    elif suit == 'D':
        r, places = CIRCLES[v]
        for u, w in places:
            c = ink(pic, u, w, r * .8, r * .5)
            circle(put, aw, ah, u * aw, w * ah, r * aw, c, c)
    else:
        for seg in BAMBOO[v]:
            mu, mv = (seg[0] + seg[2]) / 2, (seg[1] + seg[3]) / 2
            stick(put, aw, ah, seg, ink(pic, mu, mv, .06, .1))
    return res


tiles = sorted(NAMES.items())
index = [0] * 80
art = [[], [], []]                      # per size: (name, layers)
for n, (tile, name) in enumerate(tiles):
    index[tile] = n
    pic = load(name)
    for k, (_, _, _, aw, ah) in enumerate(LOOKS):
        p = small(pic) if k == 0 else large(name, pic, aw, ah)
        words = (aw + 15) // 16
        bits = [[0] * ah for _ in range(LAYERS)]
        for y, row in enumerate(p):
            for x, c in enumerate(row):
                if c is not None:
                    bits[c][y] |= 1 << (16 * words - 1 - x)
        art[k].append((name, bits))

used = [sum(1 << i for i, l in enumerate(b) if any(l)) for _, b in art[0]]
for k in (1, 2):
    for n, (_, b) in enumerate(art[k]):
        used[n] |= sum(1 << i for i, l in enumerate(b) if any(l))

with open(out, 'w') as f:
    f.write('/* made by tools/mktiles.py from upstream/tiles-v1 */\n')
    f.write(f'#define TILE_LAYERS {LAYERS}\n#define LOOKS {len(LOOKS)}\n')
    f.write('static const unsigned char tile_index[80] = {%s};\n' % ','.join(map(str, index)))
    f.write('static const unsigned char tile_used[] = {%s};\n' % ','.join(map(str, used)))
    for k, (_, _, _, aw, ah) in enumerate(LOOKS):
        words = (aw + 15) // 16
        f.write(f'static const unsigned short tile_bits{k}[] = {{\n')
        for name, bits in art[k]:
            f.write('/* %s */\n' % name)
            for layer in bits:
                f.write(''.join('0x%x,' % ((r >> 16 * (words - 1 - i)) & 0xffff)
                                for r in layer for i in range(words)) + '\n')
        f.write('};\n')
    f.write('typedef struct {\n'
            '    short w, h, edge;           /* the whole tile, its side edge */\n'
            '    short aw, ah, words;        /* the picture */\n'
            '    const unsigned short *bits; /* [tile][layer][ah * words] */\n'
            '} Look;\n')
    f.write('static const Look looks[LOOKS] = {\n')
    for k, (w, h, edge, aw, ah) in enumerate(LOOKS):
        f.write(f'    {{ {w}, {h}, {edge}, {aw}, {ah}, {(aw + 15) // 16}, tile_bits{k} }},\n')
    f.write('};\n')

if len(sys.argv) > 3:                   # a picture of the two large sizes
    rgb = [(0, 0, 0), (200, 0, 0), (0, 130, 0), (0, 0, 190), (170, 150, 0)]
    cols, rows = 12, (len(tiles) + 11) // 12
    for k in (1, 2):
        aw, ah = LOOKS[k][3:]
        words = (aw + 15) // 16
        img = [[(120, 120, 120)] * (cols * (aw + 4)) for _ in range(rows * (ah + 4))]
        for n, (_, bits) in enumerate(art[k]):
            ox, oy = n % cols * (aw + 4) + 2, n // cols * (ah + 4) + 2
            for y in range(ah):
                for x in range(aw):
                    img[oy + y][ox + x] = (255, 255, 255)
                    for l in range(LAYERS):
                        if bits[l][y] >> (16 * words - 1 - x) & 1:
                            img[oy + y][ox + x] = rgb[l]
        z = 3
        raw = b''.join(b'\0' + bytes(c for p in r for _ in range(z) for c in p)
                       for r in img for _ in range(z))
        chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
        open(f'{sys.argv[3]}{k}.png', 'wb').write(
            b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', struct.pack('>IIBBBBB', len(img[0]) * z, len(img) * z, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
