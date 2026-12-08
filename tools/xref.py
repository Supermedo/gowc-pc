"""SuperMedo GoW Collection decomp: per-function references (strings, data, calls) for a game ELF.

usage: xref.py gow1|gow2
writes work/<game>/refs.tsv: func, calls (fn addrs), strings, data addrs
and work/<game>/libmap.tsv: address ranges grouped into libraries by string anchors.
"""
import collections
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf'}


def is_str(e, v):
    try:
        b = e.read(v, 128)
    except KeyError:
        return None
    z = b.find(b'\0')
    if z >= 3 and all(32 <= c < 127 or c in (9, 10) for c in b[:z]):
        return b[:z].decode('latin1')
    return None


def scan(e, s, t):
    """linear scan with simple constant tracking: returns (calls, values referenced)"""
    n = (t - s) // 4
    ws = struct.unpack('>%dI' % n, e.read(s, 4 * n))
    regs = {}
    calls, vals = [], []
    for i, w in enumerate(ws):
        a = s + 4 * i
        op = w >> 26
        rd, ra = (w >> 21) & 31, (w >> 16) & 31
        simm = ((w & 0xffff) ^ 0x8000) - 0x8000
        if op == 18:
            tgt = (a if not (w & 2) else 0) + (((w & 0x03fffffc) ^ 0x02000000) - 0x02000000)
            if w & 1:
                calls.append(tgt)
                for r in range(13):
                    regs.pop(r, None)
        elif op == 15:
            if ra == 0:
                regs[rd] = (w & 0xffff) << 16
            elif ra == 2:
                regs[rd] = (e.toc + (simm << 16)) & 0xffffffff
            else:
                regs.pop(rd, None)
        elif op == 14:
            if ra == 0:
                regs[rd] = simm & 0xffffffff
            elif ra in regs or ra == 2:
                v = ((e.toc if ra == 2 else regs[ra]) + simm) & 0xffffffff
                regs[rd] = v
                vals.append(v)
            else:
                regs.pop(rd, None)
        elif op == 24 and ra == rd and False:
            pass
        elif op == 24:   # ori rA,rS,imm
            if rd in regs:
                regs[ra] = regs[rd] | (w & 0xffff)
                vals.append(regs[ra])
            else:
                regs.pop(ra, None)
        elif op in (32, 58) and (ra == 2 or ra in regs):
            ea = ((e.toc if ra == 2 else regs[ra]) + (simm & ~3 if op == 58 else simm)) & 0xffffffff
            vals.append(ea)
            try:
                v = e.u32(ea)
                if ra == 2:
                    regs[rd] = v
                    vals.append(v)
                else:
                    regs.pop(rd, None)
            except KeyError:
                regs.pop(rd, None)
        elif op in (34, 40, 42, 48, 50) and (ra == 2 or ra in regs):
            vals.append(((e.toc if ra == 2 else regs[ra]) + simm) & 0xffffffff)
            regs.pop(rd, None)
        elif op in (36, 37, 38, 44, 52, 54, 62) and (ra == 2 or ra in regs):
            vals.append(((e.toc if ra == 2 else regs[ra]) + simm) & 0xffffffff)
        elif op == 31 and ((w >> 1) & 0x3ff) == 444:   # or / mr
            if rd == (w >> 11) & 31 and rd in regs:
                regs[ra] = regs[rd]
            else:
                regs.pop(ra, None)
        elif op not in (16, 19, 11, 10, 46, 47, 47):
            # any other instruction writing rD: forget it (approximation)
            if op in (7, 12, 13, 20, 21, 28, 29, 30, 31):
                regs.pop(ra if op in (20, 21, 28, 29, 30) or (op == 31 and ((w >> 1) & 0x3ff) in (24, 26, 28, 60, 124, 284, 316, 412, 444, 476, 536, 539, 792, 794, 824, 826, 922, 954, 986, 27, 58, 0)) else rd, None)
    return calls, vals


def main(game):
    e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
    rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]]
    funcs = [(int(r[0], 16), int(r[1], 16), r[3], r[4]) for r in rows]
    _, stubs = e.imports()
    out = open(os.path.join(ROOT, 'work', game, 'refs.tsv'), 'w', encoding='utf-8')
    out.write('func\tcalls\timports\tstrings\n')
    strs_of = {}
    for s, t, kind, name in funcs:
        if kind == 'import':
            continue
        calls, vals = scan(e, s, t)
        imps = sorted(set(stubs[c][2] for c in calls if c in stubs))
        strs = []
        for v in vals:
            x = is_str(e, v)
            if x and x not in strs:
                strs.append(x)
        strs_of[s] = strs
        out.write('%08x\t%s\t%s\t%s\n' % (s, ','.join('%08x' % c for c in calls if c not in stubs),
                                          ','.join(imps), ' | '.join(repr(x)[1:-1][:120] for x in strs)))
    out.close()
    print('functions with string refs: %d / %d' % (sum(1 for v in strs_of.values() if v), len(strs_of)))


if __name__ == '__main__':
    main(sys.argv[1])
