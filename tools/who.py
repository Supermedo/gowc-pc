"""SuperMedo GoW Collection decomp: who refers to a function or global.

usage: who.py gow1 <addr> [...]
For a function: direct callers (bl / b), and every data word holding its OPD descriptor (vtables, callback
tables, TOC slots) with the functions that load that TOC slot. For a global: functions that load its TOC
slot (the usual way PPU code reaches a global or its section anchor).
"""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402
import data as datamod  # noqa: E402

ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf', 'gamesel': 'GAMESEL.elf', 'eboot': 'EBOOT.elf'}
TOCSEC = {'gow1': (0x4fa968, 0x504dd0), 'gow2': (0x539128, 0x543190), 'gamesel': (0x2b0588, 0x2b4de0), 'eboot': (0x426eb8, 0x4346a4)}


def main():
    game = sys.argv[1]
    e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
    nm = datamod.names(game)
    funcs = []
    for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        funcs.append((int(r[0], 16), int(r[1], 16)))
    funcs.sort()
    import bisect
    starts = [f[0] for f in funcs]

    def owner(a):
        i = bisect.bisect_right(starts, a) - 1
        if i >= 0 and funcs[i][0] <= a < funcs[i][1]:
            f = funcs[i][0]
            return '%08x %s' % (f, nm.get(f, ''))
        return '?'

    calls = {}
    toc_users = {}
    opd = dict(e.opd_entries())
    rev_opd = {v: k for k, v in opd.items()}
    code_segs = [(s[0], s[1]) for s in e.segs if s[0] < 0x480000]
    for base, d in code_segs:
        for i in range(0, len(d) - 3, 4):
            w = struct.unpack_from('>I', d, i)[0]
            op = w >> 26
            ea = base + i
            if op == 18:
                li = w & 0x3fffffc
                if li & 0x2000000:
                    li -= 0x4000000
                t = (ea + li) & 0xffffffff if not (w & 2) else li & 0xffffffff
                calls.setdefault(t, []).append(ea)
            elif op in (32, 58) and ((w >> 16) & 31) == 2:   # lwz/ld rX, off(r2)
                off = w & 0xffff
                if off & 0x8000:
                    off -= 0x10000
                toc_users.setdefault((e.toc + off) & 0xffffffff, set()).add(ea)
    lo, hi = TOCSEC[game]
    for a in (int(x, 16) for x in sys.argv[2:]):
        print('== %08x %s' % (a, nm.get(a, '')))
        for c in calls.get(a, []):
            print('  call from %08x in %s' % (c, owner(c)))
        targets = [a] + ([rev_opd[a]] if a in rev_opd else [])
        for base, d in [(s[0], s[1]) for s in e.segs]:
            for i in range(0, len(d) - 3, 4):
                if struct.unpack_from('>I', d, i)[0] in targets:
                    ea = base + i
                    if base < 0x480000 and ea < 0x480000 and not (lo <= ea < hi):
                        continue
                    if ea in opd:
                        continue
                    if lo <= ea < hi:
                        us = sorted(set(owner(u) for u in toc_users.get(ea, ())))
                        print('  toc slot %08x used by %s' % (ea, '; '.join(us)))
                    else:
                        print('  data word at %08x' % ea)


if __name__ == '__main__':
    main()
