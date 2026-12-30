#!/usr/bin/env python3
"""
Mah-Jong - build the resource file MAHJONG.RSC and the header mj_rsc.h

    tools/mkrsc.py <out.rsc> <out.h>     write both files
    tools/mkrsc.py --dump <file.rsc>     list what is in a resource file

Coordinates are in characters; a value can also be given as (chars,
pixels).  Classic GEM resource file, all words big-endian.
(Taken from the Daleks / Nono-nana projects.)
"""

import struct
import sys

# ---------------------------------------------------------------- types

G_BOX, G_TEXT, G_BOXTEXT, G_IMAGE, G_USERDEF, G_IBOX, G_BUTTON, \
    G_BOXCHAR, G_STRING, G_FTEXT, G_FBOXTEXT, G_ICON, G_TITLE = range(20, 33)

NONE = 0x0000
SELECTABLE, DEFAULT, EXIT, EDITABLE, RBUTTON, LASTOB, TOUCHEXIT = \
    0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020, 0x0040
FL3DBAK, FL3DACT, FLAG11 = 0x0400, 0x0600, 0x0800      # FLAG11: Undo key

NORMAL, SELECTED, DISABLED, OUTLINED, WHITEBAK = 0x00, 0x01, 0x08, 0x10, 0x40

# MagiC object types (CF-Lib emulates them where MagiC is missing)
MX_TITLE = WHITEBAK | 0xFF00            # underlined title (G_STRING)
MX_FRAME = WHITEBAK | 0xFE00            # group frame (G_BUTTON)
MX_RADIO = WHITEBAK | 0xFF00            # radio button, no shortcut
MX_CHECK = WHITEBAK | 0xFF00            # check box (no RBUTTON), no shortcut
def MX_BUT(pos):                        # check box with shortcut at pos
    return WHITEBAK | ((0x80 | pos) << 8)
def MX_SC(pos):                         # shortcut at position pos
    return WHITEBAK | (pos << 8)

TEXT_TYPES = (G_BUTTON, G_STRING, G_TITLE)
TED_TYPES = (G_TEXT, G_BOXTEXT, G_FTEXT, G_FBOXTEXT)
SHADOWED = 0x20
IBM, TE_LEFT, TE_CNTR = 3, 0, 2


def ted(text, just=TE_LEFT, color=0x1180, thickness=-1):
    """TEDINFO for G_TEXT/G_BOXTEXT; the text area is as long as text."""
    return dict(text=text, just=just, color=color, thickness=thickness)


def field(name, label, length, valid, x, y):
    """an editable field: label, then length characters of type valid
    ('9' digits, 'X' anything); the program fills in the text"""
    t = dict(text=' ' * length, tmpl=label + '_' * length, valid=valid * length,
             just=TE_LEFT, color=0x1100, thickness=-2)
    return obj(name, G_FBOXTEXT, EDITABLE | FL3DBAK, NORMAL, t,
               x, y, len(label) + length, 1)


def obj(name, type_, flags, state, spec, x, y, w, h, children=()):
    return dict(name=name, type=type_, flags=flags, state=state, spec=spec,
                x=x, y=y, w=w, h=h, children=list(children))


def string(name, text, x, y, w, state=NORMAL, flags=NONE):
    return obj(name, G_STRING, flags, state, text, x, y, w, 1)


# ---------------------------------------------------------------- menu

def item(label, key, name, w):
    text = '  ' + label
    text += ' ' * (w - len(text) - len(key) - 1) + key + ' '
    assert len(text) == w, text
    return string(name, text, 0, 0, w)


def menu_tree():
    bar_h = (1, 2)
    title_h = (1, 3)
    w = 22
    drop = []

    def sep():
        return string(None, '-' * w, 0, 0, w, DISABLED)

    def box(x, entries):
        for i, e in enumerate(entries):
            e['y'] = i
        drop.append(obj(None, G_BOX, NONE, NORMAL, 0x00FF1100, x, 0, w,
                        len(entries), entries))

    titles = [('T_DESK', ' MAHJONG '), ('T_FILE', ' File ')]
    tobj = []
    x = 0
    for name, text in titles:
        tobj.append(obj(name, G_TITLE, NONE, NORMAL, text, x, 0, len(text), title_h))
        x += len(text)

    acc = [string(None, '  Desk Accessory %d  ' % i, 0, 0, w) for i in range(1, 7)]
    box(2, [item('About Mah-Jong...', '', 'MI_ABOUT', w), sep()] + acc)
    box(11, [item('New game...', '^N', 'MI_NEW', w),
             item('Options...', '^P', 'MI_OPTIONS', w), sep(),
             item('Quit', '^Q', 'MI_QUIT', w)])

    return obj('MENU', G_IBOX, NONE, NORMAL, 0, 0, 0, 80, 25, [
        obj(None, G_BOX, NONE, NORMAL, 0x00001100, 0, 0, 80, bar_h, [
            obj(None, G_IBOX, NONE, NORMAL, 0, 2, 0, x, title_h, tobj),
        ]),
        obj(None, G_IBOX, NONE, NORMAL, 0, 0, title_h, 80, 19, drop),
    ])


EXITBUT = SELECTABLE | EXIT | FL3DACT
POPBOX = TOUCHEXIT | FL3DBAK
KEYSTR = TOUCHEXIT                      # label with a shortcut

POPUPS = [
    ('POP_ROUNDS', 'R_', ['  1 ', '  2 ', '  3 ', '  4 ']),
    ('POP_LIMIT', 'L_', ['  500   ', '  1000  ', '  2000  ', '  None  ']),
    ('POP_LEVEL', 'D_', ['  %-3d ' % i for i in range(11)]),
]


def info_tree():
    def line(name, text, y):
        return obj(name, G_TEXT, FL3DBAK, NORMAL, ted(text, TE_CNTR, 0x1100), 1, y, 34, 1)
    return obj('INFODLG', G_BOX, FL3DBAK, OUTLINED, 0x00021100, 0, 0, 36, 13, [
        obj('I_TITLE', G_STRING, FL3DBAK, MX_TITLE, 'About Mah-Jong', 1, 1, 14, 1),
        line('I_LINE1', 'Chinese Classical mah-jong', 3),
        line('I_LINE2', 'Atari version 0.8', 4),
        line('I_LINE3', 'from XMJ 1.17 by J. C. Bradfield', 6),
        line('I_LINE4', 'mahjong.julianbradfield.org', 7),
        line('I_LINE5', 'GNU GPL version 2 or later', 8),
        obj('I_OK', G_BUTTON, EXITBUT | DEFAULT, MX_SC(0), 'OK', 13, 11, 10, (1, 3)),
    ])


def options_tree():
    def row(prefix, label, pop, y, key=0):
        texts = dict((p[0], p[2]) for p in POPUPS)[pop]
        return [
            obj('O_%sLABEL' % prefix, G_STRING, KEYSTR, MX_SC(key), label, 2, y, 14, 1),
            obj('O_%sPOP' % prefix, G_BOXTEXT, POPBOX, SHADOWED, ted(texts[0]),
                18, y, len(texts[0]), 1),
        ]

    def check(name, text, pos, y):
        return obj(name, G_BUTTON, SELECTABLE | FL3DBAK, MX_BUT(pos), text,
                   2, y, len(text) + 4, 1)

    return obj('OPTDLG', G_BOX, FL3DBAK, OUTLINED, 0x00021100, 0, 0, 36, 19, [
        obj('O_TITLE', G_STRING, FL3DBAK, MX_TITLE, 'Options', 1, 1, 7, 1),
        obj('O_RULES', G_BUTTON, FL3DBAK, MX_FRAME, ' Rules ', 1, 3, 34, (7, 4),
            row('R', 'Rounds:', 'POP_ROUNDS', (1, 8)) +
            row('L', 'Score limit:', 'POP_LIMIT', 3, 6) + [
                check('O_SEVEN', 'Seven pairs hand', 0, (4, 8)),
                check('O_FLOWERS', 'Flowers and seasons', 0, (5, 10))]),
        obj('O_PLAYERS', G_BUTTON, FL3DBAK, MX_FRAME, ' Computer players ', 1, 11, 34, (3, 8),
            row('D', 'Difficulty:', 'POP_LEVEL', (1, 8))),
        obj('O_NOTE', G_STRING, FL3DBAK, NORMAL, 'Used for the next game',
            2, 15, 22, 1),
        obj('O_CANCEL', G_BUTTON, EXITBUT | FLAG11, MX_SC(0), 'Cancel', 13, 17, 10, (1, 3)),
        obj('O_OK', G_BUTTON, EXITBUT | DEFAULT, MX_SC(0), 'OK', 25, 17, 9, (1, 3)),
    ])


def buttons_tree():
    # the claim buttons of the table window; the program places them.  The
    # underlined letter is the key.
    def but(name, text, w, sc=None):
        return obj(name, G_BUTTON, EXITBUT, NORMAL if sc is None else MX_SC(sc),
                   text, 0, 0, w, (1, 3))
    return obj('BUTTONS', G_IBOX, NONE, NORMAL, 0, 0, 0, 80, 2, [
        but('B_PASS', 'Pass', 6, 0), but('B_CHOW0', 'Chow 123', 9, 0),
        but('B_CHOW1', 'Chow 234', 9), but('B_CHOW2', 'Chow 345', 9),
        but('B_PUNG', 'Pung', 6, 1), but('B_KONG', 'Kong', 6, 0),
        but('B_OWN0', 'Kong 1B', 9, 0), but('B_OWN1', 'Kong 2B', 9),
        but('B_OWN2', 'Kong 3B', 9), but('B_MAHJONG', 'Mah-Jong', 10, 0),
    ])


def score_tree():
    lines = [obj('S_LINE%d' % i, G_STRING, FL3DBAK, NORMAL, ' ' * 72,
                 1, (2 + i, 8), 64, 1) for i in range(18)]
    return obj('SCOREDLG', G_BOX, FL3DBAK, OUTLINED, 0x00021100, 0, 0, 66, (23, 8), [
        obj('S_TITLE', G_STRING, FL3DBAK, MX_TITLE, 'Score', 1, 1, 5, 1),
    ] + lines + [
        obj('S_OK', G_BUTTON, EXITBUT | DEFAULT, MX_SC(0), 'Continue',
            53, (20, 14), 12, (1, 3)),
    ])


def popup_tree(name, prefix, texts):
    w = len(texts[0])
    return obj(name, G_BOX, FL3DBAK, SHADOWED, 0x00FF1100, 0, 0, w, len(texts),
               [string('%s%d' % (prefix, i), t, 0, i, w, flags=SELECTABLE)
                for i, t in enumerate(texts)])


# ---------------------------------------------------------------- free strings

FREE_STRINGS = [
    ('FS_WINTITLE', ' Mah-Jong '),
    ('AL_SCREEN', '[3][Mah-Jong needs a screen|of 640x400 or more.][Cancel]'),
    ('AL_NOVDI', '[3][No VDI workstation.][Cancel]'),
    ('AL_NOWINDOW', '[3][No window left.|Please close one|and try again.][Cancel]'),
    ('AL_NEWGAME', '[2][Stop this game and|start a new one?][New game|Cancel]'),
    ('AL_NOSAVE', '[3][The settings could not|be saved.][Cancel]'),
]

TREES = [menu_tree(), info_tree(), options_tree()] + [popup_tree(*p) for p in POPUPS] + \
    [buttons_tree(), score_tree()]
# ---------------------------------------------------------------- writer

def flatten(root):
    """Objects of a tree in resource order (depth first), with links."""
    out = []

    def add(o):
        i = len(out)
        out.append(o)
        o['next'] = o['head'] = o['tail'] = -1
        prev = None
        for c in o['children']:
            j = add(c)
            if prev is None:
                o['head'] = j
            else:
                out[prev]['next'] = j
            prev = j
            out[j]['_parent'] = i
        if prev is not None:
            o['tail'] = prev
            out[prev]['next'] = i
        return i

    add(root)
    root['next'] = -1
    out[-1]['flags'] |= LASTOB
    return out


def coord(v):
    if isinstance(v, tuple):
        chars, pixels = v
        return (pixels & 0xFF) << 8 | (chars & 0xFF)
    return v & 0xFFFF


class Strings:
    def __init__(self):
        self.data = bytearray()
        self.where = {}

    def add(self, s):
        b = s.encode('latin-1') + b'\0'
        off = len(self.data)
        self.data += b
        return off


def build():
    hdr = 36
    strings = Strings()
    trees = [flatten(t) for t in TREES]

    # strings of the objects and TEDINFOs, then the free strings
    teds = []
    for objs in trees:
        for o in objs:
            if o['type'] in TEXT_TYPES:
                o['_str'] = strings.add(o['spec'])
            elif o['type'] in TED_TYPES:
                t = dict(o['spec'])
                t['_text'] = strings.add(t['text'])
                t['_empty'] = strings.add('')
                t['_tmpl'] = strings.add(t['tmpl']) if 'tmpl' in t else t['_empty']
                t['_valid'] = strings.add(t['valid']) if 'valid' in t else t['_empty']
                o['_ted'] = len(teds)
                teds.append(t)
    free = [strings.add(s) for _, s in FREE_STRINGS]
    if len(strings.data) & 1:
        strings.data += b'\0'

    str_at = hdr
    frstr_at = str_at + len(strings.data)
    ted_at = frstr_at + 4 * len(free)
    obj_at = ted_at + 28 * len(teds)
    nobs = sum(len(t) for t in trees)
    trindex_at = obj_at + 24 * nobs
    size = trindex_at + 4 * len(trees)

    out = bytearray()
    out += struct.pack('>18H',
                       0,                   # rsh_vrsn
                       obj_at,              # rsh_object
                       ted_at,              # rsh_tedinfo
                       obj_at,              # rsh_iconblk (none)
                       obj_at,              # rsh_bitblk (none)
                       frstr_at,            # rsh_frstr
                       str_at,              # rsh_string
                       obj_at,              # rsh_imdata (none)
                       obj_at,              # rsh_frimg (none)
                       trindex_at,          # rsh_trindex
                       nobs,                # rsh_nobs
                       len(trees),          # rsh_ntree
                       len(teds), 0, 0,     # rsh_nted, rsh_nib, rsh_nbb
                       len(free),           # rsh_nstring
                       0,                   # rsh_nimages
                       size)                # rsh_rssize
    out += strings.data
    for f in free:
        out += struct.pack('>L', str_at + f)
    for t in teds:
        out += struct.pack('>LLLhhhHhhhh',
                           str_at + t['_text'], str_at + t['_tmpl'],
                           str_at + t['_valid'], IBM, 0, t['just'],
                           t['color'], 0, t['thickness'],
                           len(t['text']) + 1, len(t.get('tmpl', '')) + 1)
    roots = []
    for objs in trees:
        roots.append(len(out))
        for o in objs:
            if o['type'] in TEXT_TYPES:
                spec = str_at + o['_str']
            elif o['type'] in TED_TYPES:
                spec = ted_at + 28 * o['_ted']
            else:
                spec = o['spec']
            out += struct.pack('>hhhHHHLHHHH', o['next'], o['head'], o['tail'],
                               o['type'], o['flags'], o['state'] & 0xFFFF,
                               spec & 0xFFFFFFFF, coord(o['x']), coord(o['y']),
                               coord(o['w']), coord(o['h']))
    for r in roots:
        out += struct.pack('>L', r)
    assert len(out) == size
    return bytes(out), trees


def header(trees):
    lines = ['/* mj_rsc.h - written by tools/mkrsc.py, do not edit */', '',
             '#ifndef MJ_RSC_H', '#define MJ_RSC_H', '']
    for t, objs in enumerate(trees):
        lines.append('#define %-16s %d    /* tree */' % (objs[0]['name'], t))
        for i, o in enumerate(objs[1:], 1):
            if o['name']:
                lines.append('#define %-16s %d' % (o['name'], i))
        lines.append('')
    lines.append('/* free strings */')
    for i, (name, _) in enumerate(FREE_STRINGS):
        lines.append('#define %-16s %d' % (name, i))
    lines += ['', '#endif', '']
    return '\n'.join(lines)


# ---------------------------------------------------------------- dump

def dump(path):
    d = open(path, 'rb').read()
    h = struct.unpack('>18H', d[:36])
    names = ('vrsn object tedinfo iconblk bitblk frstr string imdata frimg '
             'trindex nobs ntree nted nib nbb nstring nimages rssize').split()
    print(' '.join('%s=%d' % kv for kv in zip(names, h)))
    obj_at, frstr_at, trindex_at = h[1], h[5], h[9]

    def cstr(off):
        return d[off:d.index(b'\0', off)].decode('latin-1')

    for t in range(h[11]):
        root, = struct.unpack('>L', d[trindex_at + 4 * t:trindex_at + 4 * t + 4])
        print('tree %d' % t)
        i = 0
        while True:
            o = struct.unpack('>hhhHHHLHHHH', d[root + 24 * i:root + 24 * i + 24])
            nxt, head, tail, typ, flags, state, spec, x, y, w, hh = o
            if typ in TEXT_TYPES:
                text = repr(cstr(spec))
            elif typ in TED_TYPES:
                text = 'ted ' + repr(cstr(struct.unpack('>L', d[spec:spec + 4])[0]))
            else:
                text = '$%08X' % spec
            print('  %2d n%3d h%3d t%3d type %2d fl $%04X st $%04X %-24s %04X %04X %04X %04X'
                  % (i, nxt, head, tail, typ, flags, state, text, x, y, w, hh))
            if flags & LASTOB:
                break
            i += 1
    for i in range(h[15]):
        off, = struct.unpack('>L', d[frstr_at + 4 * i:frstr_at + 4 * i + 4])
        print('string %d: %r' % (i, cstr(off)))


def main():
    if len(sys.argv) == 3 and sys.argv[1] == '--dump':
        dump(sys.argv[2])
    elif len(sys.argv) == 3:
        data, trees = build()
        open(sys.argv[1], 'wb').write(data)
        open(sys.argv[2], 'w').write(header(trees))
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
