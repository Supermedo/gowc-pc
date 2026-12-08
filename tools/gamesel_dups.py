"""SuperMedo GoW Collection decomp: GAMESEL functions whose code is the same as a GOW1 / GOW2 function.

usage: gamesel_dups.py [--list]   -> work/gamesel/dups.tsv, summary on stdout

GAMESEL.self (the PS3 game-select menu, work/bin/GAMESEL.elf) links the same SDK libraries as the games (the C
library, SCREAM, the stream player...). A GAMESEL function pairs with a GOW1 (else GOW2) function when:
  - their words are equal with every address field masked (tools/match.py norm: branch displacements, TOC
    offsets, lis/addi address halves; also r13 thread-local offsets), and
  - every TOC load reads the same kind of thing in both: a string with the same text, a float/double
    constant with the same value, a function descriptor (calls are compared through the pair map), or a
    data address (any; data addresses differ per executable), and
  - every bl callee is itself a pair (or both are the same PS3 import), checked to a fixpoint.
dups.tsv columns: gamesel size game addr status file
  status: done (tagged in src/ as decompiled), lib (an SDK function replaced by a PC version), todo
  file: the src/ file that holds the tagged function (when done/lib)
The GOW1/GOW2 C++ is reused for GAMESEL only once the gamesel target compiles that file; until then a pair
says "this code is already written", not "GAMESEL has it". Tag @gamesel only where the gamesel build has it.
"""
import collections
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402
from match import norm  # noqa: E402
import progress  # noqa: E402


def norm2(w):
    """match.norm, and r13 (thread-local storage) offsets masked too: TLS layouts differ per executable"""
    op = w >> 26
    if ((w >> 16) & 31) == 13 and op in (14, 15, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 48, 50, 52, 54, 58, 62):
        return w & 0xffff0000
    return norm(w)


class Bin:
    def __init__(self, g, elf):
        self.g = g
        self.e = Elf(os.path.join(ROOT, 'work', 'bin', elf))
        rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'work', g, 'functions.tsv')).readlines()[1:]]
        self.funcs = {int(r[0], 16): int(r[2]) for r in rows if r[3] != 'import'}
        self.imports = {int(r[0], 16): r[4] for r in rows if r[3] == 'import'}
        self.opd = dict(self.e.opd_entries())
        secs = {i: (a, a + size) for i, a, off, size, flags, typ in self.e.sections}
        self.rodata = secs[12]

    def words(self, s):
        n = self.funcs[s] // 4
        ws = list(struct.unpack('>%dI' % n, self.e.read(s, 4 * n)))
        while ws and ws[-1] in (0, 0x60000000):
            ws.pop()
        return ws

    def toc_value(self, w):
        d = w & 0xffff
        if (w >> 26) in (58, 62):
            d &= 0xfffc
        if d & 0x8000:
            d -= 0x10000
        op = w >> 26
        size = 8 if op in (50, 51, 54, 55, 58) else 4
        try:
            raw = self.e.read(self.e.toc + d, size)
        except KeyError:
            return ('?',)
        if op in (48, 49, 50, 51):                      # lfs / lfd straight from the TOC
            return ('const', raw)
        v = struct.unpack('>I', raw[:4])[0]
        if v in self.opd:
            return ('fn', self.opd[v])
        if self.rodata[0] <= v < self.rodata[1]:
            try:
                b = self.e.read(v, 64)
            except KeyError:
                return ('ro', v)
            z = b.find(b'\0')
            if z >= 2 and all(32 <= c < 127 or c in (9, 10) for c in b[:z]):
                return ('str', b[:z])
            return ('ro',)   # other read-only data (tables, anchors): not compared
        if self.e.seg_of(v):
            return ('data',)
        return ('val', v)

    def sig(self, s):
        """(normalized words, TOC facts, callees)"""
        ws = self.words(s)
        facts, calls = [], []
        for i, w in enumerate(ws):
            op = w >> 26
            if op == 18 and (w & 1):
                d = w & 0x03fffffc
                if d & 0x02000000:
                    d -= 0x04000000
                calls.append(s + 4 * i + d)
            elif op in (32, 48, 50, 58) and ((w >> 16) & 31) == 2:
                f = self.toc_value(w)
                if f[0] == 'fn':
                    calls.append(f[1])
                    f = ('fn',)
                facts.append(f)
        nw = [norm2(w) for w in ws]
        tls = set()   # addis rX, r13, hi ... addi rD, rX, lo: a thread-local address
        for i, w in enumerate(ws):
            if w >> 26 == 15 and ((w >> 16) & 31) == 13:
                tls.add((w >> 21) & 31)
            elif w >> 26 == 14 and ((w >> 16) & 31) in tls:
                nw[i] = w & 0xffff0000
        return tuple(nw), tuple(facts), calls


def main():
    gs = Bin('gamesel', 'GAMESEL.elf')
    others = [Bin('gow1', 'GOW1.elf'), Bin('gow2', 'GOW2.elf')]
    done = progress.tags()
    lib = progress.tags(lib=True)
    where = {}
    for d, _, files in os.walk(os.path.join(ROOT, 'src')):
        for f in files:
            if f.endswith(('.cpp', '.h', '.inc')) and os.sep + 'gen' not in d:
                p = os.path.join(d, f)
                for m in re.finditer(r'@(?:lib\s+)?(gow1|gow2)(?:-inline)?\s+([0-9a-fA-F]{8})',
                                     open(p, encoding='utf-8', errors='replace').read()):
                    where.setdefault((m.group(1), int(m.group(2), 16)), os.path.relpath(p, ROOT).replace(os.sep, '/'))
    sigs = {a: gs.sig(a) for a in gs.funcs}
    cand = {}
    for o in others:
        by = collections.defaultdict(list)
        osig = {}
        for a in o.funcs:
            try:
                osig[a] = o.sig(a)
            except KeyError:
                continue
            by[osig[a][:2]].append(a)
        for a, sg in sigs.items():
            if a in cand or not sg[0]:
                continue
            l = by.get(sg[:2])
            if l:
                cand[a] = (o, {b: osig[b][2] for b in l})
    # fixpoint: a GOW function stays a partner while every callee pairs too (one of the callee's partners, or
    # the same PS3 import)
    changed = True
    while changed:
        changed = False
        for a in list(cand):
            o, partners = cand[a]
            for b in list(partners):
                ocalls = partners[b]
                ok = len(ocalls) == len(sigs[a][2])
                for x, y in zip(sigs[a][2], ocalls):
                    if not ok:
                        break
                    if x in gs.imports:
                        ok = gs.imports[x] == o.imports.get(y)
                    elif x == a:
                        ok = y == b
                    else:
                        ok = x in cand and cand[x][0] is o and y in cand[x][1]
                if not ok:
                    del partners[b]
                    changed = True
            if not partners:
                del cand[a]
    # one partner each: a decompiled one first
    for a in list(cand):
        o, partners = cand[a]
        best = sorted(partners, key=lambda b: (b not in done[o.g] and b not in lib[o.g], b))[0]
        cand[a] = (o, best, None)
    tot = sum(gs.funcs.values())
    out = os.path.join(ROOT, 'work', 'gamesel', 'dups.tsv')
    st = collections.Counter()
    with open(out, 'w') as f:
        f.write('gamesel\tsize\tgame\taddr\tstatus\tfile\n')
        for a in sorted(cand):
            o, b, _ = cand[a]
            s = 'done' if b in done[o.g] else 'lib' if b in lib[o.g] else 'todo'
            st[s] += gs.funcs[a]
            f.write('%08x\t%d\t%s\t%08x\t%s\t%s\n' % (a, gs.funcs[a], o.g, b, s, where.get((o.g, b), '')))
    n = sum(gs.funcs[a] for a in cand)
    print('GAMESEL code %d bytes in %d functions; the same code as a GOW1/GOW2 function: %d functions, %d bytes '
          '(%.1f%%): decompiled %d bytes, SDK-replaced %d bytes, not done %d bytes' % (
              tot, len(gs.funcs), len(cand), n, 100.0 * n / tot, st['done'], st['lib'], st['todo']))
    if '--list' in sys.argv:
        for a in sorted(cand):
            print('%08x %s %08x' % (a, cand[a][0].g, cand[a][1]))


if __name__ == '__main__':
    main()
