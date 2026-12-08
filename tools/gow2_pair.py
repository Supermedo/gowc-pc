"""SuperMedo GoW Collection decomp: verified GOW2 <-> GOW1 function pairs (which decompiled GOW1 code is also
GOW2 code, as it is).

usage: gow2_pair.py            -> work/gow2/pairs.tsv, work/gow2/gmap.tsv, summary on stdout

tools/gow2_share.py's "exact" class compares instruction words with every address-like field masked (match.norm),
which also hides li/lis/ori immediates, branch displacements and the constants a TOC slot points to. Here every
candidate pair with equal normalized words is checked field by field:
  - li/lis/ori/addis immediates and relative branch displacements must be equal, unless the lis/addi (or lis/ori,
    lis/load) pair builds an address in both games;
  - TOC loads: a slot holding an address in both games is followed through the register it is loaded into; loads
    through it from read-only data (.rodata constants, strings) must read equal bytes in both games; data/bss
    addresses become a GOW1 -> GOW2 global map (gmap.tsv, with vote counts); a slot holding a value (an inline
    TOC constant) must hold the same value;
  - calls (bl, tail b, function descriptors loaded from the TOC) give callee pairs.
A verified pair is "closed" when every callee pair is itself a closed pair, or both callees are the same PS3
import (greatest fixpoint). Only closed pairs are shareable as they are: the C++ for the GOW1 function, calling
the C++ for its callees, then does what the GOW2 function does.

pairs.tsv columns: gow2 size class gow1 gow1_status note
  class: closed   verified, every callee closed (tag @gow2 on the GOW1 function)
         open     verified, but a callee is not (note: the first such call, gow2->gow1 callee)
         data     equal code, different constants/immediates (note: the first difference)
         shape / near / new   from share.tsv (not checked here)
"""
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402
from match import norm  # noqa: E402
import progress  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

WIDTH = {32: 4, 33: 4, 34: 1, 35: 1, 36: 4, 37: 4, 38: 1, 39: 1, 40: 2, 41: 2, 42: 2, 43: 2, 44: 2, 45: 2,
         48: 4, 49: 4, 50: 8, 51: 8, 52: 4, 53: 4, 54: 8, 55: 8}
LOADS = {32, 33, 34, 35, 40, 41, 42, 43, 48, 49, 50, 51}
STORES = {36, 37, 38, 39, 44, 45, 52, 53, 54, 55, 62, 47}


def sext16(v):
    return v - 0x10000 if v & 0x8000 else v


class Game:
    def __init__(self, g):
        self.e = e = Elf(os.path.join(ROOT, 'work', 'bin', g.upper() + '.elf'))
        rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'work', g, 'functions.tsv')).readlines()[1:]]
        self.funcs = {int(r[0], 16): int(r[2]) for r in rows if r[3] != 'import'}
        self.imports = {int(r[0], 16): r[4] for r in rows if r[3] == 'import'}
        self.mem_end = max(s[0] + len(s[1]) for s in e.segs)
        secs = {i: (a, a + size) for i, a, off, size, flags, typ in e.sections}
        self.rodata = secs[12]
        self.opd = e.opd_range()
        self.data_lo = e.segs[1][0]
        self.toc = e.toc

    def words(self, s):
        n = self.funcs[s] // 4
        ws = list(struct.unpack('>%dI' % n, self.e.read(s, 4 * n)))
        while ws and ws[-1] in (0, 0x60000000):   # alignment padding (zeros, nops) after the last blr
            ws.pop()
        return ws

    def kind(self, v):
        if self.rodata[0] <= v < self.rodata[1]:
            return 'ro'
        if self.opd[0] <= v < self.opd[1]:
            return 'opd'
        if self.e.text_va <= v < self.e.text_end:
            return 'code'
        if self.data_lo <= v < self.mem_end:
            return 'data'
        return None

    def rd(self, v, n):
        try:
            return self.e.read(v, n)
        except KeyError:
            return None


def same_const(g1, g2, v1, v2, n):
    """bytes at v1 (GOW1) and v2 (GOW2) are equal, words that are addresses in both games excepted"""
    b1, b2 = g1.rd(v1, n), g2.rd(v2, n)
    if b1 is None or b2 is None or len(b1) != len(b2):
        return False
    if b1 == b2:
        return True
    if n < 4:
        return False
    for k in range(0, n - 3, 4):
        w1, w2 = struct.unpack('>I', b1[k:k + 4])[0], struct.unpack('>I', b2[k:k + 4])[0]
        if w1 != w2 and not (g1.kind(w1) and g2.kind(w2)):
            return False
    return b1[n & ~3:] == b2[n & ~3:]


def looks_string(b):
    z = b.find(b'\0')
    return z > 0 and all(32 <= c < 127 or c in (9, 10, 13) for c in b[:z])


def compare(g1, a, ws1, g2, b, ws2, gvotes, anchor=False):
    """field-by-field check of an equal-norm pair -> (None | difference text, callee pairs)
    anchor: also accept loads/stores through a data address loaded from the TOC whose displacements differ by
    the same amount for every access through that address (GOW2 anchors some globals at another symbol of
    their section: base 0x7eea64 + 8 where GOW1 has 0x69843c + 4)"""
    adelta = {}    # (v1, v2) -> the displacement difference seen through that base
    calls = []
    track = {}     # reg -> (v1, v2, kind) an address held in both games
    lis = {}       # reg -> (hi1, hi2, index) a lis whose immediates differ, waiting for its low half
    n = len(ws1)
    end1, end2 = a + 4 * n, b + 4 * n

    def addr_pair(v1, v2, why):
        k1, k2 = g1.kind(v1), g2.kind(v2)
        if not k1 or k1 != k2:
            return 'not the same kind of address (%s): %08x/%08x' % (why, v1, v2)
        if k1 == 'data':
            gvotes[(v1, v2)] += 1
        elif k1 == 'ro':
            gvotes[(v1, v2, 'r')] += 1
        if k1 == 'ro':
            s1, s2 = g1.rd(v1, 256), g2.rd(v2, 256)
            if s1 and s2 and looks_string(s1) and looks_string(s2) and s1[:s1.find(b'\0')] != s2[:s2.find(b'\0')]:
                return 'string differs (%s): %08x/%08x' % (why, v1, v2)
        elif k1 == 'opd':
            c1, c2 = g1.rd(v1, 4), g2.rd(v2, 4)
            if c1 and c2:
                calls.append((struct.unpack('>I', c1)[0], struct.unpack('>I', c2)[0]))
        return None

    for i in range(n):
        w1, w2 = ws1[i], ws2[i]
        op = w1 >> 26
        rd_, ra = (w1 >> 21) & 31, (w1 >> 16) & 31
        if op == 18:   # b / bl
            d1 = ((w1 & 0x03fffffc) ^ 0x02000000) - 0x02000000
            d2 = ((w2 & 0x03fffffc) ^ 0x02000000) - 0x02000000
            t1, t2 = (a + 4 * i + d1) & 0xffffffff, (b + 4 * i + d2) & 0xffffffff
            if w1 & 2:
                if w1 != w2:
                    return 'absolute branch differs at +%x' % (4 * i), calls
            elif (w1 & 1) or not (a <= t1 < end1):
                calls.append((t1, t2))
            elif d1 != d2:
                return 'branch displacement at +%x' % (4 * i), calls
            continue
        if op == 16:
            if w1 != w2:
                return 'conditional branch at +%x' % (4 * i), calls
            continue
        if w1 == w2 and op not in LOADS and op not in (14, 15, 24, 25, 58) and not (op in STORES or op == 31):
            # an unchanged instruction: it may overwrite a tracked register
            if op in (20, 21, 23, 26, 27, 28, 29, 30):   # rotates, xori/andi...: rA is the destination
                track.pop(ra, None)
                lis.pop(ra, None)
            elif op not in (10, 11, 17, 19, 59, 63):   # compares, sc, branches, FP: no GPR written
                track.pop(rd_, None)
                lis.pop(rd_, None)
            continue
        if op == 15 and ra == 0:   # lis
            hi1, hi2 = (w1 & 0xffff) << 16, (w2 & 0xffff) << 16
            track.pop(rd_, None)
            lis[rd_] = (hi1, hi2, i)
            continue
        if op == 14 or op == 15:   # addi / addis
            im1, im2 = sext16(w1 & 0xffff), sext16(w2 & 0xffff)
            if op == 15:
                im1, im2 = im1 << 16, im2 << 16
            if ra == 2:
                v1, v2 = (g1.toc + im1) & 0xffffffff, (g2.toc + im2) & 0xffffffff
                err = addr_pair(v1, v2, 'toc+')
                if err:
                    return err, calls
                lis.pop(rd_, None)
                track[rd_] = (v1, v2, g1.kind(v1))
            elif ra in lis:
                hi1, hi2, _ = lis.pop(ra)
                v1, v2 = (hi1 + im1) & 0xffffffff, (hi2 + im2) & 0xffffffff
                if v1 != v2:
                    err = addr_pair(v1, v2, 'lis/addi')
                    if err:
                        return err, calls
                    track[rd_] = (v1, v2, g1.kind(v1))
                else:
                    track.pop(rd_, None)
                if rd_ != ra:
                    pass
                lis.pop(rd_, None)
            elif ra in track and im1 == im2:
                v1, v2, k = track[ra]
                lis.pop(rd_, None)
                track[rd_] = ((v1 + im1) & 0xffffffff, (v2 + im2) & 0xffffffff, k)
            elif w1 != w2:
                return ('li' if ra == 0 else 'addi') + ' immediate at +%x: %x/%x' % (4 * i, w1 & 0xffff, w2 & 0xffff), calls
            else:
                track.pop(rd_, None)
                lis.pop(rd_, None)
            continue
        if op in (24, 25):   # ori / oris rA, rS, imm
            rs = rd_
            if w1 != w2:
                if op == 24 and rs in lis:
                    hi1, hi2, _ = lis.pop(rs)
                    v1, v2 = hi1 | (w1 & 0xffff), hi2 | (w2 & 0xffff)
                    err = addr_pair(v1, v2, 'lis/ori')
                    if err:
                        return err, calls
                    track[ra] = (v1, v2, g1.kind(v1))
                    continue
                return 'ori/oris immediate at +%x' % (4 * i), calls
            if rs in lis and op == 24:   # lis/ori with equal halves: a plain constant
                lis.pop(rs)
            track.pop(ra, None)
            lis.pop(ra, None)
            continue
        if op in LOADS or op in STORES or op == 58:
            if op == 58:
                width = 4 if (w1 & 3) == 2 else 8
            else:
                width = WIDTH.get(op, 4)
            o1, o2 = sext16(w1 & 0xfffc if op in (58, 62) else w1 & 0xffff), sext16(w2 & 0xfffc if op in (58, 62) else w2 & 0xffff)
            if ra == 2:   # TOC slot
                s1, s2 = (g1.toc + o1) & 0xffffffff, (g2.toc + o2) & 0xffffffff
                if op in STORES:
                    err = addr_pair(s1, s2, 'toc store')
                    if err:
                        return err, calls
                    continue
                b1, b2 = g1.rd(s1, width), g2.rd(s2, width)
                if b1 is None or b2 is None:
                    return 'toc slot outside the image at +%x' % (4 * i), calls
                if op == 32:   # lwz: an address, or an inline constant
                    v1, v2 = struct.unpack('>I', b1)[0], struct.unpack('>I', b2)[0]
                    if g1.kind(v1) and g2.kind(v2):
                        err = addr_pair(v1, v2, 'toc slot')
                        if err:
                            return err, calls
                        lis.pop(rd_, None)
                        track[rd_] = (v1, v2, g1.kind(v1))
                        continue
                    if v1 != v2:
                        return 'toc constant at +%x: %08x/%08x' % (4 * i, v1, v2), calls
                    track.pop(rd_, None)
                    lis.pop(rd_, None)
                    continue
                if b1 != b2:
                    # a small-data variable read straight from the TOC area: the same variable, maybe another value
                    k1 = g1.kind(s1)
                    if k1 == 'data' and op in (32, 33, 34, 35, 40, 41, 42, 43) and False:
                        pass
                    return 'toc value at +%x (%s/%s)' % (4 * i, b1.hex(), b2.hex()), calls
                if op not in (48, 49, 50, 51):
                    track.pop(rd_, None)
                    lis.pop(rd_, None)
                continue
            if w1 != w2:
                if ra in lis and (w1 & 0xffff0000) == (w2 & 0xffff0000):
                    hi1, hi2, _ = lis.pop(ra)
                    v1, v2 = (hi1 + o1) & 0xffffffff, (hi2 + o2) & 0xffffffff
                    err = addr_pair(v1, v2, 'lis/load')
                    if err:
                        return err, calls
                    if op in LOADS and g1.kind(v1) == 'ro' and not same_const(g1, g2, v1, v2, width):
                        return 'rodata value at +%x' % (4 * i), calls
                    if op in LOADS and op not in (48, 49, 50, 51):
                        track.pop(rd_, None)
                    continue
                if anchor and ra in track and track[ra][2] == 'data' and (w1 & 0xffff0000) == (w2 & 0xffff0000):
                    v1, v2, k = track[ra]
                    d = o2 - o1
                    if (v1, v2) not in adelta:
                        adelta[(v1, v2)] = d
                        gvotes[(v1, v2)] -= 1
                        gvotes[(v1, (v2 + d) & 0xffffffff)] += 1
                    if adelta[(v1, v2)] == d:
                        if op in LOADS and op not in (48, 49, 50, 51):
                            track.pop(rd_, None)
                            lis.pop(rd_, None)
                        continue
                return 'load/store at +%x' % (4 * i), calls
            if ra in lis:   # equal immediates: the lis is a plain constant base
                lis.pop(ra)
            if ra in track and op in LOADS:
                v1, v2, k = track[ra]
                if k == 'ro' and not same_const(g1, g2, (v1 + o1) & 0xffffffff, (v2 + o2) & 0xffffffff, width):
                    return 'constant at +%x (%08x/%08x)' % (4 * i, v1 + o1, v2 + o2), calls
                if k == 'data':
                    gvotes[((v1 + o1) & 0xffffffff, (v2 + o2) & 0xffffffff)] += 0   # seen, not counted twice
            if op in LOADS and op not in (48, 49, 50, 51):
                track.pop(rd_, None)
                lis.pop(rd_, None)
            continue
        if op == 31:
            if w1 != w2:
                return 'x-form at +%x' % (4 * i), calls
            xo = (w1 >> 1) & 0x3ff
            if xo in (444, 316, 412, 284, 476, 124, 954, 922, 986, 26, 58, 24, 536, 792, 824, 27, 539, 794, 28, 60):
                dst = ra   # or/xor/and/shifts/extsb...: rA is the destination
            else:
                dst = rd_
            if xo in (151, 183, 215, 247, 407, 439, 663, 695, 727, 759, 149, 181, 662, 918, 150, 214, 0, 32):
                continue   # stores and compares write no GPR (fp stores: fine too)
            track.pop(dst, None)
            lis.pop(dst, None)
            continue
        if w1 != w2:
            return 'instruction at +%x: %08x/%08x' % (4 * i, w1, w2), calls
    if lis:
        for r, (hi1, hi2, k) in lis.items():
            if hi1 != hi2:
                return 'lis immediate at +%x not used as an address' % (4 * k), calls
    # strings / constant tables a tracked rodata address points to, passed on without a load here
    return None, calls


def main():
    g1, g2 = Game('gow1'), Game('gow2')
    done = progress.tags(skip=progress.quarantined())['gow1']
    lib = progress.tags(lib=True, skip=progress.quarantined())['gow1']

    def status(a):
        return 'done' if a in done else ('lib' if a in lib else 'todo')

    fp1 = collections.defaultdict(list)
    ws1, ws2 = {}, {}
    for a in g1.funcs:
        ws1[a] = g1.words(a)
        fp1[tuple(norm(w) for w in ws1[a])].append(a)
    votes = {}
    ok = {}        # gow2 -> {gow1: callee pairs}
    diff = {}      # gow2 -> first difference
    for b in g2.funcs:
        ws2[b] = g2.words(b)
        cands = fp1.get(tuple(norm(w) for w in ws2[b]))
        if not cands:
            continue
        for a in cands:
            v = collections.Counter()
            err, calls = compare(g1, a, ws1[a], g2, b, ws2[b], v)
            if err:
                diff.setdefault(b, '%08x: %s' % (a, err))
                continue
            ok.setdefault(b, {})[a] = calls
            votes[(b, a)] = v
    # GOW1 functions split in two by the function list (a short head whose code runs on into the next
    # "function", the GOW1 C++ tags the second part @gow1-inline): GOW2's whole function pairs with the head
    fpm = collections.defaultdict(list)
    for a, z in g1.funcs.items():
        a2 = a + z
        if z % 4 == 0 and a2 in ws1 and z <= 64:
            head = list(struct.unpack('>%dI' % (z // 4), g1.e.read(a, z)))
            if not head or head[-1] >> 26 == 18 or head[-1] in (0x4e800020, 0x4e800420):
                continue   # the head ends in a branch / blr: a real function of its own
            fpm[tuple(norm(w) for w in head + ws1[a2])].append((a, head + ws1[a2]))
    merged = 0
    for b in g2.funcs:
        if b in ok:
            continue
        for a, ws in fpm.get(tuple(norm(w) for w in ws2[b]), ()):
            v = collections.Counter()
            err, calls = compare(g1, a, ws, g2, b, ws2[b], v)
            if err:
                diff.setdefault(b, '%08x: %s' % (a, err))
                continue
            ok.setdefault(b, {})[a] = calls
            votes[(b, a)] = v
            diff.pop(b, None)
            merged += 1
    print('  GOW1 functions split in two that are one GOW2 function: %d' % merged)
    # the same code with globals anchored elsewhere (compare(anchor=True)): candidates by a looser fingerprint
    # that also masks the displacements of loads / stores
    def loose(w):
        op = w >> 26
        if op in LOADS or op in STORES or op == 58:
            return norm(w) & 0xffff0000
        return norm(w)
    fpl = collections.defaultdict(list)
    for a in g1.funcs:
        fpl[tuple(loose(w) for w in ws1[a])].append(a)
    anchored = 0
    for b in g2.funcs:
        if b in ok:
            continue
        for a in fpl.get(tuple(loose(w) for w in ws2[b]), ()):
            v = collections.Counter()
            err, calls = compare(g1, a, ws1[a], g2, b, ws2[b], v, anchor=True)
            if err:
                continue
            ok.setdefault(b, {})[a] = calls
            votes[(b, a)] = v
            diff.pop(b, None)
            anchored += 1
    print('  pairs equal but for globals anchored at another symbol: %d' % anchored)
    # pairs checked by hand (work/gow2/pairs_manual.tsv): the calls pair up in order
    def bl_targets(g, a, ws):
        out = []
        for i, w in enumerate(ws):
            if w >> 26 == 18 and not (w & 2):
                t = (a + 4 * i + (((w & 0x03fffffc) ^ 0x02000000) - 0x02000000)) & 0xffffffff
                if (w & 1) or not (a <= t < a + 4 * len(ws)):
                    out.append(t)
        return out
    mp = os.path.join(ROOT, 'work', 'gow2', 'pairs_manual.tsv')
    manual = 0
    trusted = set()   # (gow1, gow2) callee pairs accepted by hand (see below)
    if os.path.exists(mp):
        for l in open(mp, encoding='utf-8').readlines()[1:]:
            r = l.rstrip('\n').split('\t')
            if len(r) < 2 or not r[0].strip():
                continue
            b, a = int(r[0], 16), int(r[1], 16)
            w2b = ws2[b]
            if len(r) >= 4 and r[3].startswith('size='):
                # GOW2's function list cut the function in pieces: its words over the given size (b69)
                w2b = [int.from_bytes(g2.rd(b + 4 * i, 4), 'big') for i in range(int(r[3][5:], 16) // 4)]
            c1, c2 = bl_targets(g1, a, ws1[a]), bl_targets(g2, b, w2b)
            if len(r) >= 4 and '=' in r[3] and not r[3].startswith('size='):
                # the callees given by hand (gow2=gow1,...): GOW2 code that drops a few cases (#if in the C++).
                # gow2=gow1! (b70): the C++ calls a per-game helper there (GOW1 its callee, GOW2 another
                # function decompiled for GOW2), so that callee pair counts as closed
                # gow2=- : a call only GOW2 makes (#if GOWC_GAME == 2 in the C++; the callee is GOW2 code of its own)
                extra2 = set()
                for t in r[3].split(','):
                    if t.endswith('!'):
                        x, y = t[:-1].split('=')
                        trusted.add((int(y, 16), int(x, 16)))
                    elif t.endswith('=-'):
                        extra2.add(int(t[:-2], 16))
                c2 = [t for t in c2 if t not in extra2]
                cp = dict((int(x, 16), int(y.rstrip('!'), 16)) for x, y in (t.split('=') for t in r[3].split(',')
                                                                            if not t.endswith('=-')))
                if all(t in cp for t in c2):
                    c2 = sorted(set(c2))
                    c1 = [cp[t] for t in c2]
            if len(c1) != len(c2):
                print('  manual pair %08x/%08x: %d/%d calls, skipped' % (b, a, len(c2), len(c1)))
                continue
            ok[b] = {a: list(zip(c1, c2))}
            # the global map from TOC slots loaded at the same place in both (lwz rX, d(r2))
            v = collections.Counter()
            if len(ws1[a]) == len(w2b):
                for w1, w2 in zip(ws1[a], w2b):
                    if w1 >> 26 == 32 and w2 >> 26 == 32 and (w1 >> 16) & 31 == 2 and (w2 >> 16) & 31 == 2:
                        s1 = (g1.toc + (((w1 & 0xffff) ^ 0x8000) - 0x8000)) & 0xffffffff
                        s2 = (g2.toc + (((w2 & 0xffff) ^ 0x8000) - 0x8000)) & 0xffffffff
                        r1, r2 = g1.rd(s1, 4), g2.rd(s2, 4)
                        if r1 and r2:
                            v1, v2 = int.from_bytes(r1, 'big'), int.from_bytes(r2, 'big')
                            k1 = g1.kind(v1)
                            if k1 and k1 == g2.kind(v2) and k1 in ('data', 'ro'):
                                v[(v1, v2) if k1 == 'data' else (v1, v2, 'r')] += 1
            votes[(b, a)] = v
            diff.pop(b, None)
            manual += 1
    print('  pairs checked by hand: %d' % manual)
    # pairs refused by hand (work/gow2/pairs_reject.tsv: gow2, gow1, note; b74): equal words, other behaviour
    rp = os.path.join(ROOT, 'work', 'gow2', 'pairs_reject.tsv')
    if os.path.exists(rp):
        for l in open(rp, encoding='utf-8').readlines()[1:]:
            r = l.rstrip('\n').split('\t')
            if len(r) < 2 or not r[0].strip():
                continue
            b, a = int(r[0], 16), int(r[1], 16)
            if b in ok:
                ok[b].pop(a, None)
                if not ok[b]:
                    del ok[b]
    # callee check: both PS3 imports with the same name, or a verified pair, or GOW2's callee decompiled in
    # src/gow2 under the C++ name of GOW1's callee (shared C++ calling it binds to the GOW2 version in gow2)
    import srcnames
    n1 = srcnames.scan()['gow1']
    n2 = srcnames.scan([os.path.join(ROOT, 'src', 'gow2')], exclude=('gow2/boot/static_init.cpp',))['gow2']
    same_name = {(a, b) for b, nm in n2.items() for a in [a for a, x in n1.items() if x == nm]}
    print('  callees decompiled for GOW2 under the GOW1 name: %d' % len(same_name))

    # GOW1 callees implemented in src/sdk (PC replacements and decompiled SDK code): that library is built
    # once for both games, so a GOW2 callee whose own code equals one (a verified pair, even when its deeper
    # callees differ inside the PS3 SDK) is served by the same PC code
    sdk1 = set()
    for d, _, fs in os.walk(os.path.join(ROOT, 'src', 'sdk')):
        for f in fs:
            if f.endswith(('.cpp', '.h', '.inc')):
                t = open(os.path.join(d, f), encoding='utf-8', errors='replace').read()
                for rx in (progress.TAG, progress.LIB):
                    sdk1.update(int(m.group(2), 16) for m in rx.finditer(t) if m.group(1) == 'gow1')
    print('  GOW1 functions implemented in src/sdk: %d' % len(sdk1))

    def callee_ok(t1, t2, good):
        if t1 in g1.imports or t2 in g2.imports:
            return g1.imports.get(t1) == g2.imports.get(t2)
        if t1 in sdk1 and t2 in ok and t1 in ok[t2]:
            return True
        return (t2 in good and t1 in good[t2]) or (t1, t2) in same_name or (t1, t2) in trusted

    rank = {'done': 0, 'lib': 1, 'todo': 2}
    import bisect
    # globals checked by hand (work/gow2/gmap_manual.tsv: gow1, gow2, note): they win over any vote
    man = {}
    mp = os.path.join(ROOT, 'work', 'gow2', 'gmap_manual.tsv')
    if os.path.exists(mp):
        for l in open(mp).readlines()[1:]:
            r = l.rstrip('\n').split('\t')
            if len(r) >= 2 and r[0] and not r[0].startswith('#'):
                man[int(r[0], 16)] = int(r[1], 16)
    print('  globals checked by hand: %d' % len(man))
    BIG = (1 << 30, 1 << 30)
    best = {k: (v, BIG) for k, v in man.items()}       # gow1 -> (gow2, weight) from the last pass
    rbest = {v: (k, BIG) for k, v in man.items()}      # gow2 -> (gow1, weight)

    def disagree(b, a):
        # how many of the pair's data globals go against the map so far (the pick among several candidates)
        return sum(1 for k, n in votes[(b, a)].items() if n and len(k) == 2 and (
            (k[0] in best and best[k[0]][0] != k[1]) or (k[1] in rbest and rbest[k[1]][0] != k[0])))

    passes = 0
    while True:
        passes += 1
        good = {b: set(c) for b, c in ok.items()}
        changed = True
        while changed:
            changed = False
            for b in list(good):
                for a in list(good[b]):
                    if not all(callee_ok(t1, t2, good) for t1, t2 in ok[b][a]):
                        good[b].discard(a)
                        changed = True
                if not good[b]:
                    del good[b]

        # one GOW1 partner per GOW2 function: decompiled first, then the one nearest to where the neighbours point
        uniq = {b: next(iter(s)) for b, s in good.items() if len(s) == 1}
        keys = sorted(uniq)

        def expect(b):
            i = bisect.bisect_left(keys, b)
            ds = []
            for j in (i - 1, i, i + 1, i - 2, i + 2):
                if 0 <= j < len(keys) and keys[j] != b:
                    ds.append(uniq[keys[j]] - keys[j])
            return b + (sorted(ds)[len(ds) // 2] if ds else 0)

        pick = {}
        for b, s in good.items():
            e = expect(b)
            pick[b] = min(s, key=lambda a: (disagree(b, a), rank[status(a)], abs(a - e)))
        openp = {}
        for b, s in ok.items():
            if b in good or len(ws2[b]) == 1:   # a one-branch thunk to a callee that differs is no pair at all
                continue
            e = expect(b)
            a = min(s, key=lambda a: (disagree(b, a), rank[status(a)], abs(a - e)))
            bad = next(((t1, t2) for t1, t2 in s[a] if not callee_ok(t1, t2, good)), None)
            openp[b] = (a, 'callee %08x->%08x' % (bad[1], bad[0]) if bad else '')
        # the global map from the chosen pairs; a pair whose data globals do not follow it is not the same code
        # (several GOW2 copies of one GOW1 function, each with its own globals: the native function has one set);
        # only map entries with a strong vote (or checked by hand) drop pairs: a guess from tiny look-alikes does not
        # a vote is strong when its GOW2 function had one GOW1 candidate (a tiny getter with 60 look-alikes
        # only guesses its globals); weight = (strong votes, votes)
        gvotes = collections.Counter()
        gstrong = collections.Counter()
        for b, a in list(pick.items()) + [(b, v[0]) for b, v in openp.items()]:
            gvotes.update(votes[(b, a)])
            if len(ok.get(b, ())) == 1:
                gstrong.update(votes[(b, a)])
        best = {k: (v, BIG) for k, v in man.items()}
        rbest = {v: (k, BIG) for k, v in man.items()}
        for k, n in gvotes.items():
            if n and len(k) == 2:
                w = (gstrong[k], n)
                if k[0] not in man and (k[0] not in best or w > best[k[0]][1]):
                    best[k[0]] = (k[1], w)
                if k[1] not in rbest or w > rbest[k[1]][1]:
                    rbest[k[1]] = (k[0], w)
        dropped = 0
        for b in list(ok):
            for a in list(ok[b]):
                wrong = next((k for k, n in votes[(b, a)].items() if n and len(k) == 2 and k[0] in best and best[k[0]][0] != k[1] and best[k[0]][1][0] > 0), None)
                if wrong:
                    diff.setdefault(b, '%08x: global %08x is %08x here, %08x elsewhere' % (a, wrong[0], wrong[1], best[wrong[0]][0]))
                    del ok[b][a]
                    dropped += 1
                    continue
                # the other way round: the GOW2 global belongs to another GOW1 global with more (strong) votes
                # (not for the vtables at the start of .data: GOW1 keeps identical copies GOW2 has once)
                wrong = next((k for k, n in votes[(b, a)].items() if n and len(k) == 2 and k[1] >= 0x520000 and k[1] in rbest and
                              rbest[k[1]][0] != k[0] and rbest[k[1]][1][0] > 0 and rbest[k[1]][1] > (gstrong[k], gvotes[k])), None)
                if wrong:
                    diff.setdefault(b, '%08x: global %08x is %08x here, but %08x is %08x' % (
                        a, wrong[0], wrong[1], wrong[1], rbest[wrong[1]][0]))
                    del ok[b][a]
                    dropped += 1
            if not ok[b]:
                del ok[b]
        print('  pass: %d closed, %d open, %d pairs dropped for their globals' % (len(pick), len(openp), dropped))
        if not dropped or passes >= 12:
            break

    # who votes for each map entry (work/gow2/gmap_votes.tsv): gow1, gow2, then up to 4 voting pairs
    # gow2/gow1(number of GOW1 candidates the GOW2 function had); a map entry backed only by functions with
    # several candidates (tiny getters) is a guess
    src = collections.defaultdict(list)
    for b, a in list(pick.items()) + [(b, v[0]) for b, v in openp.items()]:
        for k, n in votes[(b, a)].items():
            if n and len(k) == 2:
                src[k].append('%08x/%08x(%d)' % (b, a, len(ok.get(b, {a: 0}))))
    with open(os.path.join(ROOT, 'work', 'gow2', 'gmap_votes.tsv'), 'w') as f:
        f.write('gow1\tgow2\tpairs\n')
        for k in sorted(src):
            f.write('%08x\t%08x\t%s\n' % (k[0], k[1], ' '.join(sorted(src[k])[:4])))

    share = {}
    for l in open(os.path.join(ROOT, 'work', 'gow2', 'share.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        share[int(r[0], 16)] = r
    cnt, byt = collections.Counter(), collections.Counter()
    out = os.path.join(ROOT, 'work', 'gow2', 'pairs.tsv')
    with open(out, 'w') as f:
        f.write('gow2\tsize\tclass\tgow1\tgow1_status\tnote\n')
        for b in sorted(g2.funcs):
            z = g2.funcs[b]
            if b in pick:
                c, a, note = 'closed', pick[b], ''
            elif b in openp:
                c, (a, note) = 'open', openp[b]
            elif b in diff:
                c, a, note = 'data', int(diff[b][:8], 16), diff[b][10:]
            else:
                r = share.get(b)
                c = r[2] if r and r[2] != 'exact' else 'new'
                a = int(r[4], 16) if r and r[4] != '-' and c != 'new' else None
                note = ''
            st = status(a) if a is not None else '-'
            f.write('%08x\t%d\t%s\t%s\t%s\t%s\n' % (b, z, c, '%08x' % a if a is not None else '-', st, note))
            cnt[c] += 1
            byt[c] += z
            cnt[(c, st)] += 1
            byt[(c, st)] += z
    tot = sum(g2.funcs.values())
    print('GOW2 %d functions, %d bytes' % (len(g2.funcs), tot))
    for c in ('closed', 'open', 'data', 'shape', 'near', 'new'):
        print('  %-6s %5d functions %8d bytes (%5.1f%%)  partner done %d (%d B) lib %d (%d B)' % (
            c, cnt[c], byt[c], 100.0 * byt[c] / tot, cnt[(c, 'done')], byt[(c, 'done')], cnt[(c, 'lib')], byt[(c, 'lib')]))
    # the global map: the most voted GOW2 address for each GOW1 data / rodata address
    best = {}
    for k, n in gvotes.items():
        if n and k[0] not in man and (k[0] not in best or n > best[k[0]][1]):
            best[k[0]] = (k[1], n)
    conflicts = collections.Counter(k[0] for k in set((k[0], k[1]) for k, n in gvotes.items() if n and k[0] not in man))
    for k, v in man.items():
        best[k] = (v, max(1, gvotes[(k, v)]))
        conflicts[k] = 1
    # a GOW2 data global claimed by several GOW1 globals: only the one the pass loop chose keeps it
    for v1 in list(best):
        v2 = best[v1][0]
        if v2 in rbest and rbest[v2][0] != v1 and v1 not in man:
            del best[v1]
    gout = os.path.join(ROOT, 'work', 'gow2', 'gmap.tsv')
    with open(gout, 'w') as f:
        f.write('gow1\tgow2\tvotes\tcandidates\n')
        for v1 in sorted(best):
            f.write('%08x\t%08x\t%d\t%d\n' % (v1, best[v1][0], best[v1][1], conflicts[v1]))
    print('  global map: %d GOW1 data addresses (%d with conflicting GOW2 partners)' % (
        len(best), sum(1 for v in conflicts.values() if v > 1)))
    print('written', out, gout)


if __name__ == '__main__':
    main()
