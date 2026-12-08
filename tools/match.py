"""SuperMedo GoW Collection decomp: match functions between GOW1 and GOW2 (shared engine/library code).

usage: match.py work/bin/GOW1.elf work/gow1 work/bin/GOW2.elf work/gow2 out.tsv
A function's fingerprint = its instruction words with addresses masked out (branch displacements,
TOC offsets, lis/addi address halves). Unique equal fingerprints pair up; then pairs are extended through
the call graph (i-th call of a matched pair -> i-th call of its partner, when fingerprints are equal or
sizes match exactly).
"""
import collections
import hashlib
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402


def load_funcs(tsv):
    rows = [l.rstrip('\n').split('\t') for l in open(tsv).readlines()[1:]]
    return [(int(r[0], 16), int(r[1], 16), r[3], r[4]) for r in rows]


def norm(w):
    op = w >> 26
    if op == 18:                      # b/bl: keep AA/LK only
        return 0x48000000 | (w & 3)
    if op == 16:                      # bc: keep BO/BI/AA/LK
        return w & 0xffff0003
    if op in (14, 15, 24, 25) and ((w >> 16) & 31 in (0, 2) or op in (15, 24, 25)):   # addi/addis/ori/oris address halves
        return w & 0xffff0000
    if op in (32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 58, 62):
        if (w >> 16) & 31 == 2:       # TOC-relative load/store
            return w & 0xffff0000
    return w


def fingerprints(e, funcs):
    fp, calls = {}, {}
    for s, t, kind, name in funcs:
        n = (t - s) // 4
        ws = struct.unpack('>%dI' % n, e.read(s, 4 * n))
        # trim trailing zero padding
        while ws and ws[-1] == 0:
            ws = ws[:-1]
        fp[s] = hashlib.sha1(struct.pack('>%dI' % len(ws), *[norm(w) for w in ws])).hexdigest()[:16] + ':%d' % len(ws)
        cl = []
        for i, w in enumerate(ws):
            if w >> 26 == 18 and (w & 1):
                a = s + 4 * i
                cl.append(a + (((w & 0x03fffffc) ^ 0x02000000) - 0x02000000))
        calls[s] = cl
    return fp, calls


def main(e1p, w1, e2p, w2, out):
    e1, e2 = Elf(e1p), Elf(e2p)
    f1, f2 = load_funcs(os.path.join(w1, 'functions.tsv')), load_funcs(os.path.join(w2, 'functions.tsv'))
    fp1, c1 = fingerprints(e1, f1)
    fp2, c2 = fingerprints(e2, f2)
    by1, by2 = collections.defaultdict(list), collections.defaultdict(list)
    for s, h in fp1.items():
        by1[h].append(s)
    for s, h in fp2.items():
        by2[h].append(s)
    pair, how = {}, {}
    for h, l1 in by1.items():
        l2 = by2.get(h)
        if l2 and len(l1) == 1 and len(l2) == 1:
            pair[l1[0]] = l2[0]
            how[l1[0]] = 'exact'
    # call-graph propagation
    rev = set(pair.values())
    changed = True
    while changed:
        changed = False
        for a, b in list(pair.items()):
            ca, cb = c1.get(a, []), c2.get(b, [])
            if len(ca) != len(cb):
                continue
            for x, y in zip(ca, cb):
                if x in pair or y in rev or x not in fp1 or y not in fp2:
                    continue
                if fp1[x] == fp2[y] or fp1[x].split(':')[1] == fp2[y].split(':')[1]:
                    pair[x] = y
                    rev.add(y)
                    how[x] = 'callgraph' if fp1[x] != fp2[y] else 'exact-cg'
                    changed = True
    names1 = {s: n for s, t, k, n in f1}
    with open(out, 'w') as f:
        f.write('gow1\tgow2\thow\tname\n')
        for a in sorted(pair):
            f.write('%08x\t%08x\t%s\t%s\n' % (a, pair[a], how[a], names1[a]))
    size1 = {s: t - s for s, t, k, n in f1}
    tot = sum(size1.values())
    m = sum(size1[a] for a in pair)
    same = sum(size1[a] for a in pair if how[a] != 'callgraph')
    print('GOW1 functions %d, matched in GOW2 %d (%.1f%% of GOW1 code; identical code %.1f%%)' % (
        len(f1), len(pair), 100.0 * m / tot, 100.0 * same / tot))
    print('by kind:', collections.Counter(how.values()))


if __name__ == '__main__':
    main(*sys.argv[1:6])
