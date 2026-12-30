"""callers.py program saved-profile: inclusive cycles of the main functions
and who calls them."""
import bisect, re, subprocess, sys
prg, saved = sys.argv[1:]
nm = subprocess.run(['m68k-atari-mint-nm', '-n', prg], capture_output=True,
                    text=True).stdout.split('\n')
syms = [(int(f[0], 16), f[2]) for f in (l.split(None, 2) for l in nm)
        if len(f) == 3 and f[1] in 'tT' and not f[2].startswith(('.L', 'L'))
        and not f[2].endswith('.o')]
addrs = [a for a, _ in syms]
text = open(saved).read()
base = int(re.search(r'PROGRAM_TEXT:\s*0x([0-9a-f]+)', text)[1], 16)
name = lambda a: syms[bisect.bisect_right(addrs, a - base) - 1][1] \
    if base <= a < 0xe00000 else 'ROM'
calls = {}
for line in text.split('\n'):
    m = re.match(r'0x([0-9a-f]+): (.*), (\S+)$', line)
    if not m:
        continue
    for c in re.finditer(r'0x([0-9a-f]+) = (\d+) \w (\d+)/\d+/(\d+)', m[2]):
        d = calls.setdefault(m[3], {})
        k = name(int(c[1], 16))
        n, cyc = d.get(k, (0, 0))
        d[k] = (n + int(c[2]), cyc + int(c[4]))
for f in ['_eval', '_evalhand', '_chances_to_win', '_player_can_mah_jong',
          '_maybe_switch_strategy.constprop.0', '_decide_discard.constprop.0',
          '_client_find_sets', 'copy16', '___muldf3', '___udivsi3_internal',
          '_memcpy', '___malloc', '_timesub.isra.1']:
    d = calls.get(f, {})
    print(f, ' '.join(f'{k}:{n}x/{c/1e6:.0f}M'
                      for k, (n, c) in sorted(d.items(), key=lambda x: -x[1][1])[:5]))
