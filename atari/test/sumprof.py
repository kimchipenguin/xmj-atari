"""sumprof.py program saved-profile hatari-log: cycles per function."""
import bisect, re, subprocess, sys

prg, saved, log = sys.argv[1:]
nm = subprocess.run(['m68k-atari-mint-nm', '-n', prg], capture_output=True,
                    text=True).stdout.split('\n')
syms = []
for line in nm:
    f = line.split(None, 2)
    if len(f) == 3 and f[1] in 'tT' and not f[2].startswith(('.L', 'L')) \
            and not f[2].endswith('.o'):
        syms.append((int(f[0], 16), f[2]))
addrs = [a for a, _ in syms]
base = int(re.search(r'PROGRAM_TEXT:\s*0x([0-9a-f]+)', open(saved).read())[1], 16)
total, per = 0, {}
for line in open(log, errors='replace'):
    m = re.match(r'0x([0-9a-f]{6})\s+[0-9.]+%\s+(\d+)', line)
    if not m:
        continue
    a, cycles = int(m[1], 16), int(m[2])
    name = 'TOS ROM' if a >= 0xe00000 else \
        syms[bisect.bisect_right(addrs, a - base) - 1][1]
    per[name] = per.get(name, 0) + cycles
    total += cycles
for name, c in sorted(per.items(), key=lambda x: -x[1])[:20]:
    print(f'{100 * c / total:5.1f}%  {name}')
