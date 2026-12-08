"""SuperMedo GoW Collection decomp: class census from vtables.

A vtable (GCC, no RTTI) is a run of OPD-descriptor addresses in the data segment, preceded by
offset-to-top and a null typeinfo word. For each vtable this lists its slots, the functions that load it
(constructors/destructors store it at +0 of the object), the vtables sharing its first slots (likely base or
sibling classes), and a name guess from slot functions that just return a string.

usage: vtables.py gow1 [--tsv]       writes work/<game>/vtables.tsv; prints a summary
       vtables.py gow1 <vt_addr>     details for one vtable
"""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402
import data as datamod  # noqa: E402

ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf'}
DATA_LO = {'gow1': 0x4d0000, 'gow2': 0x510000}


def find_vtables(e, opd, lo, hi):
    seg = [s for s in e.segs if s[0] <= lo < s[0] + len(s[1])][0]
    base, d = seg[0], seg[1]
    vts = []
    a = lo
    while a < hi:
        v = e.u32(a)
        if v in opd and e.u32(a - 4) == 0 and e.u32(a - 8) in (0,) or (v in opd and e.u32(a - 4) == 0 and e.u32(a - 8) >= 0xffff0000):
            n = 0
            while a + 4 * n < hi and e.u32(a + 4 * n) in opd:
                n += 1
            if n >= 2:
                vts.append((a, n, s32(e.u32(a - 8))))
                a += 4 * n
                continue
        a += 4
    return vts


def s32(v):
    return v - (1 << 32) if v & 0x80000000 else v


def returns_string(e, code):
    """name guess: the function is 'lwz r3, X(r2); blr' (returns a TOC string)"""
    try:
        w0, w1 = e.u32(code), e.u32(code + 4)
    except KeyError:
        return None
    if (w0 >> 26) == 32 and ((w0 >> 21) & 31) == 3 and ((w0 >> 16) & 31) == 2 and w1 == 0x4e800020:
        off = w0 & 0xffff
        off = off - 0x10000 if off & 0x8000 else off
        try:
            p = e.u32((e.toc + off) & 0xffffffff)
            s = e.cstr(p)
            if 2 <= len(s) < 64 and all(32 <= ord(c) < 127 for c in s):
                return s
        except KeyError:
            return None
    return None


def main():
    game = sys.argv[1]
    e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
    opd = dict(e.opd_entries())
    opd_lo = min(opd)
    vts = find_vtables(e, opd, DATA_LO[game] + 8, opd_lo)
    nm = datamod.names(game)
    # TOC slots holding each vtable address -> functions using them
    toc_lo = e.toc - 0x8000
    slot_of = {}
    for off in range(0, 0x10000, 4):
        try:
            v = e.u32(toc_lo + off)
        except KeyError:
            continue
        slot_of.setdefault(v, []).append(toc_lo + off)
    users = {}
    seg = e.segs[0]
    base, d = seg[0], seg[1]
    funcs = []
    for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        funcs.append((int(r[0], 16), int(r[1], 16)))
    funcs.sort()
    import bisect
    starts = [f[0] for f in funcs]
    for i in range(0, len(d) - 3, 4):
        w = struct.unpack_from('>I', d, i)[0]
        if (w >> 26) == 32 and ((w >> 16) & 31) == 2:
            off = w & 0xffff
            off = off - 0x10000 if off & 0x8000 else off
            slot = (e.toc + off) & 0xffffffff
            k = bisect.bisect_right(starts, base + i) - 1
            users.setdefault(slot, set()).add(funcs[k][0] if k >= 0 else 0)
    rows = []
    by_first = {}
    for a, n, top in vts:
        slots = [opd[e.u32(a + 4 * k)] for k in range(n)]
        by_first.setdefault(tuple(slots[:2]), []).append(a)
        us = set()
        for s in slot_of.get(a, []):
            us |= users.get(s, set())
        name = None
        for c in slots:
            name = name or returns_string(e, c)
        rows.append((a, n, top, slots, sorted(us), name))
    if len(sys.argv) > 2 and sys.argv[2] != '--tsv':
        want = int(sys.argv[2], 16)
        for a, n, top, slots, us, name in rows:
            if a == want:
                print('vtable %08x  %d slots  offset-to-top %d  name guess %s' % (a, n, top, name))
                for k, c in enumerate(slots):
                    print('  +%03x  %08x %s' % (4 * k, c, nm.get(c, '')))
                print('  loaded by: ' + ' '.join('%08x %s' % (u, nm.get(u, '')) for u in us))
        return
    out = os.path.join(ROOT, 'work', game, 'vtables.tsv')
    with open(out, 'w', encoding='utf-8') as fp:
        fp.write('vtable\tslots\toffset_to_top\tname_guess\tloaded_by\tslot_functions\n')
        for a, n, top, slots, us, name in rows:
            fp.write('%08x\t%d\t%d\t%s\t%s\t%s\n' % (a, n, top, name or '', ','.join('%08x' % u for u in us),
                                                     ','.join('%08x' % c for c in slots)))
    named = sum(1 for r in rows if r[5])
    print('%d vtables (%d with a name guess, %d secondary) -> %s' % (
        len(rows), named, sum(1 for r in rows if r[2]), out))


if __name__ == '__main__':
    main()
