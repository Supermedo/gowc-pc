# gow2_dups.py: GOW2 functions not yet tagged whose code is identical to a tagged one
# (local branches compared relative, calls / far branches by absolute target). Prints: dup size = tagged file.
# --toc: TOC loads (lwz / ld / lfs / lfd off r2) compared by the slot's contents, not its offset
# (a copy built in another unit has its own TOC slots holding the same addresses).
# Tag a hit as an extra @gow2 on the tagged function, unless the dup is still referenced as fn_<addr> (then wire it first).
import os, re, sys, struct
sys.path.insert(0, 'F:/gowc_pc/tools')
from ps3elf import Elf
ROOT = 'F:/gowc_pc'
TAG = re.compile(r'@gow2(?:-inline)?\s+([0-9a-fA-F]{8})')
done = {}
for dp, dn, fn in os.walk(ROOT + '/src'):
    if '/gen' in dp.replace(chr(92), '/'): continue
    for f in fn:
        if f.endswith(('.cpp', '.h', '.c')):
            p = os.path.join(dp, f)
            for l in open(p, encoding='utf-8', errors='replace'):
                for m in TAG.finditer(l): done.setdefault(int(m.group(1), 16), os.path.relpath(p, ROOT))
fun = {}
for l in open(ROOT + '/work/gow2/functions.tsv').readlines()[1:]:
    r = l.split('\t'); fun[int(r[0], 16)] = int(r[2])
e = Elf(ROOT + '/work/bin/GOW2.elf')
TOCMODE = '--toc' in sys.argv
TOC = 0x541128   # GOW2's r2 (one TOC)
def norm(a, n):
    b = e.read(a, n)
    out = []
    for i in range(0, n - n % 4, 4):
        w = struct.unpack('>I', b[i:i+4])[0]
        op = w >> 26
        if op in (16, 18) and not (w & 2):
            d = (w & 0x03fffffc) if op == 18 else (w & 0xfffc)
            bits = 26 if op == 18 else 16
            if d & (1 << (bits - 1)): d -= 1 << bits
            t = a + i + d
            keep = w & (0xfc000003 if op == 18 else 0xffff0003)
            out.append((keep, 'L', t - a) if a <= t < a + n else (keep, 'X', t))
            continue
        if TOCMODE and op in (32, 58, 48, 50) and ((w >> 16) & 31) == 2:
            d = w & 0xffff
            if op == 58: d &= 0xfffc
            if d & 0x8000: d -= 0x10000
            sz = 8 if op in (58, 50) else 4
            out.append((w & 0xffe00000, 'T', e.read(TOC + d, sz)))
            continue
        out.append(w)
    return tuple(out)
by = {}
for a, n in fun.items():
    if a in done and n >= 16:
        try: by.setdefault(norm(a, n), a)
        except Exception: pass
tot = 0
for a, n in sorted(fun.items()):
    if a in done or n < 16: continue
    try: k = norm(a, n)
    except Exception: continue
    if k in by:
        tot += n
        print(f'{a:08x} {n:5d} = {by[k]:08x} {done[by[k]]}')
print('total bytes', tot, file=sys.stderr)
