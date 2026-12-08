"""SuperMedo GoW Collection decomp: split a game's code into translation units / libraries.

The compiler emits a TU's static-init function (_GLOBAL__I_*) after the TU's other functions, so every
entry of the .ctors table ends a unit. Units without static data are merged into the next one; the
strings and SDK imports each unit uses tell what it is.

usage: tumap.py gow1|gow2 [--md out.md]   (prints units: range, functions, bytes, done, imports, strings)
"""
import collections
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402
import progress  # noqa: E402

CTORS = {'gow1': 0x4d0260, 'gow2': 0x5102a0}   # the last .ctors entry (runs first)
ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf'}


def ctor_ends(game, e):
    opd = dict(e.opd_entries())
    p, out = CTORS[game], []
    while e.u32(p) != 0xffffffff:
        v = e.u32(p)
        out.append(opd.get(v, v))
        p -= 4
    return sorted(out)


def main():
    game = sys.argv[1]
    e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
    funcs = []
    for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        if r[3] != 'import':
            funcs.append((int(r[0], 16), int(r[2])))
    funcs.sort()
    refs = {}
    for l in open(os.path.join(ROOT, 'work', game, 'refs.tsv'), encoding='utf-8').readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        refs[int(r[0], 16)] = (r[2].split(',') if r[2] else [], r[3])
    strings = {}
    for l in open(os.path.join(ROOT, 'work', game, 'strings.tsv'), encoding='utf-8', errors='replace').readlines():
        a, s = l.rstrip('\n').split('\t', 1)
        strings[int(a, 16)] = s
    done = progress.tags()[game]
    ends = ctor_ends(game, e)
    units, cur = [], []
    bi = 0
    for a, sz in funcs:
        cur.append((a, sz))
        while bi < len(ends) and ends[bi] <= a:
            bi += 1
            if cur:
                units.append(cur)
                cur = []
    if cur:
        units.append(cur)
    md = '--md' in sys.argv
    out = []
    for i, u in enumerate(units):
        imp, strs = collections.Counter(), []
        for a, _ in u:
            im, st = refs.get(a, ([], ''))
            imp.update(x for x in im if x)
            for v in st.split(' | '):
                if len(v) > 6 and v not in strs:
                    strs.append(v)
        nb = sum(s for _, s in u)
        nd = sum(1 for a, _ in u if a in done)
        imps = ' '.join(k for k, _ in imp.most_common(6))
        st = ' | '.join(s[:60] for s in strs[:4])
        out.append('%3d %08x-%08x %5d fn %8d B done %4d  %s  %s' % (
            i, u[0][0], u[-1][0] + u[-1][1], len(u), nb, nd, imps, st))
    print('\n'.join(out))


if __name__ == '__main__':
    main()
