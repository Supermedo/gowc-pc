"""SuperMedo GoW Collection decomp: how much of GOW2 is GOW1 code we already have (survey for the GOW2 plan).

usage: gow2_share.py [out.tsv]   (default work/gow2/share.tsv)

Every GOW2 function is compared with the GOW1 functions, relocation-insensitively (branch / call targets,
TOC offsets and address halves masked, as tools/match.py does):
  exact  its normalized words equal those of a GOW1 function (any copy)
  shape  same instruction count and the same opcodes / registers, only immediates differ (struct offsets,
         constants); a near-identical kind
  near   best GOW1 candidate (call-graph neighbours of matched pairs, or MinHash buckets of 3-word shingles)
         has a word-level similarity ratio >= 0.85
  new    none of the above
For each GOW2 function the GOW1 partner and whether that partner is decompiled (@gow1 tag in src/) or an SDK
replacement (@lib gow1) are written. A summary goes to stdout.
"""
import collections
import difflib
import hashlib
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402
from match import norm  # noqa: E402
import progress  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NEAR = float(os.environ.get('GOW2_NEAR', '0.85'))   # the near threshold


def load(game):
    rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]]
    return [(int(r[0], 16), int(r[2]), r[3]) for r in rows if r[3] != 'import']


def words(e, s, size):
    n = size // 4
    ws = list(struct.unpack('>%dI' % n, e.read(s, 4 * n)))
    while ws and ws[-1] == 0:
        ws.pop()
    return ws


def shape(w):
    """opcode + register fields, immediates dropped (D-form: the 16-bit field; others kept as normalized)."""
    op = w >> 26
    if op in (7, 8, 10, 11, 12, 13, 14, 15, 24, 25, 26, 27, 28, 29) or 32 <= op <= 55 or op in (58, 62):
        return w & 0xffff0000
    return norm(w)


def calls(s, ws):
    out = []
    for i, w in enumerate(ws):
        if w >> 26 == 18 and (w & 1):
            out.append(s + 4 * i + (((w & 0x03fffffc) ^ 0x02000000) - 0x02000000))
    return out


def fp(seq):
    return hashlib.sha1(struct.pack('>%dI' % len(seq), *seq)).hexdigest()[:16] + ':%d' % len(seq)


NH, BANDS = 24, 8   # MinHash: 24 hashes in 8 bands of 3
_rng = np.random.default_rng(64)
_A = _rng.integers(1, (1 << 31) - 1, NH, dtype=np.int64)
_B = _rng.integers(0, (1 << 31) - 1, NH, dtype=np.int64)
_P = (1 << 31) - 1


def minhash(nw):
    if len(nw) < 3:
        return None
    a = np.array(nw, dtype=np.int64)
    sh = (a[:-2] * 1000003 ^ a[1:-1] * 7919 ^ a[2:]) & 0x7fffffff
    sh = np.unique(sh)
    h = (sh[None, :] * _A[:, None] + _B[:, None]) % _P
    return h.min(axis=1)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'work', 'gow2', 'share.tsv')
    e1 = Elf(os.path.join(ROOT, 'work', 'bin', 'GOW1.elf'))
    e2 = Elf(os.path.join(ROOT, 'work', 'bin', 'GOW2.elf'))
    f1, f2 = load('gow1'), load('gow2')
    done = progress.tags(skip=progress.quarantined())['gow1']
    lib = progress.tags(lib=True, skip=progress.quarantined())['gow1']

    info1, info2 = {}, {}
    for f, e, info in ((f1, e1, info1), (f2, e2, info2)):
        for s, size, kind in f:
            ws = words(e, s, size)
            nw = [norm(w) for w in ws]
            info[s] = {'size': size, 'nw': nw, 'fp': fp(nw), 'sp': fp([shape(w) for w in ws]), 'calls': calls(s, ws)}

    def status(a):
        return 'done' if a in done else ('lib' if a in lib else 'todo')

    # GOW1 lookups, preferring a decompiled copy
    rank = {'done': 0, 'lib': 1, 'todo': 2}
    by_fp, by_sp = {}, {}
    for a in sorted(info1, key=lambda a: rank[status(a)]):
        by_fp.setdefault(info1[a]['fp'], a)
        by_sp.setdefault(info1[a]['sp'], a)

    match, how, ratio = {}, {}, {}
    for b, i in info2.items():
        if i['fp'] in by_fp:
            match[b], how[b], ratio[b] = by_fp[i['fp']], 'exact', 1.0
        elif i['sp'] in by_sp:
            match[b], how[b] = by_sp[i['sp']], 'shape'
            ratio[b] = difflib.SequenceMatcher(None, i['nw'], info1[match[b]]['nw'], autojunk=False).ratio()

    # near: candidates from the call graph of matched pairs and from MinHash buckets
    cands = collections.defaultdict(set)
    for b, a in list(match.items()):
        cb, ca = info2[b]['calls'], info1[a]['calls']
        if len(cb) == len(ca):
            for y, x in zip(cb, ca):
                if y in info2 and x in info1 and y not in match:
                    cands[y].add(x)
    buckets = collections.defaultdict(list)
    mh1 = {}
    for a, i in info1.items():
        if len(i['nw']) >= 6:
            m = minhash(i['nw'])
            mh1[a] = m
            for k in range(BANDS):
                buckets[(k, tuple(m[k * 3:(k + 1) * 3]))].append(a)
    for b, i in info2.items():
        if b in match or len(i['nw']) < 6:
            continue
        m = minhash(i['nw'])
        for k in range(BANDS):
            for a in buckets.get((k, tuple(m[k * 3:(k + 1) * 3])), ())[:40]:
                cands[b].add(a)
    for b, cs in cands.items():
        if b in match:
            continue
        nb = info2[b]['nw']
        best, bestr = None, 0.0
        for a in cs:
            na = info1[a]['nw']
            if min(len(na), len(nb)) < NEAR * max(len(na), len(nb)):
                continue
            sm = difflib.SequenceMatcher(None, nb, na, autojunk=False)
            if sm.quick_ratio() < NEAR or sm.real_quick_ratio() < NEAR:
                continue
            r = sm.ratio()
            if r > bestr or (r == bestr and best is not None and rank[status(a)] < rank[status(best)]):
                best, bestr = a, r
        if best is not None and bestr >= NEAR:
            match[b], how[b], ratio[b] = best, 'near', bestr

    tot = collections.Counter()
    cnt = collections.Counter()
    with open(out, 'w') as f:
        f.write('gow2\tsize\thow\tratio\tgow1\tgow1_status\n')
        for b in sorted(info2):
            h = how.get(b, 'new')
            a = match.get(b)
            st = status(a) if a is not None else '-'
            f.write('%08x\t%d\t%s\t%.3f\t%s\t%s\n' % (b, info2[b]['size'], h, ratio.get(b, 0.0),
                                                     '%08x' % a if a is not None else '-', st))
            tot[h] += info2[b]['size']
            cnt[h] += 1
            tot[(h, st)] += info2[b]['size']
            cnt[(h, st)] += 1
    allb = sum(i['size'] for i in info2.values())
    print('GOW2: %d functions, %d bytes' % (len(info2), allb))
    for h in ('exact', 'shape', 'near', 'new'):
        print('  %-6s %6d functions %8d bytes (%5.1f%%)' % (h, cnt[h], tot[h], 100.0 * tot[h] / allb), end='')
        if h != 'new':
            print('   GOW1 partner done %d (%d B), lib %d (%d B), todo %d (%d B)' % (
                cnt[(h, 'done')], tot[(h, 'done')], cnt[(h, 'lib')], tot[(h, 'lib')], cnt[(h, 'todo')], tot[(h, 'todo')]))
        else:
            print()
    # tiny functions (<= 16 bytes: returns, thunks) match by coincidence as often as by sharing
    tiny = [b for b in info2 if how.get(b) == 'exact' and info2[b]['size'] <= 16]
    print('  of exact: %d tiny (<= 16 B, %d B)' % (len(tiny), sum(info2[b]['size'] for b in tiny)))
    # exact pairs whose calls all go to matching callees (the same call order, the callee matched to the same
    # GOW1 function or one with equal code): such a function can be shared with its callees as they are
    closed = 0
    closed_b = 0
    for b, a in match.items():
        if how[b] != 'exact':
            continue
        cb, ca = info2[b]['calls'], info1[a]['calls']
        ok = len(cb) == len(ca) and all(
            (y in match and (match[y] == x or (x in info1 and info1[match[y]]['fp'] == info1[x]['fp']))) for y, x in zip(cb, ca))
        if ok:
            closed += 1
            closed_b += info2[b]['size']
    print('  exact with every callee matched alike: %d functions, %d bytes' % (closed, closed_b))
    # where the GOW1 partners live (GOW1 map areas, see HANDOFF Facts)
    areas = [(0x10000, 'game code'), (0x166000, 'engine'), (0x1dd000, 'renderer'), (0x248e5c, 'FIOS/SPURS/audio'),
             (0x286a70, 'evaluators/assets/components/XML'), (0x3184f8, 'C++ lib'), (0x342a34, 'game/AI + STL'),
             (0x3d2000, 'SCREAM/synth'), (0x3fa000, 'boost/STL engine'), (0x440000, 'locale/libc'), (0x4c9460, 'end')]
    def area(a):
        for (lo, n), (hi, _) in zip(areas, areas[1:]):
            if lo <= a < hi:
                return n
        return '?'
    ab = collections.Counter()
    for b, a in match.items():
        ab[area(a)] += info2[b]['size']
    print('  matched bytes by GOW1 area:', ', '.join('%s %d' % (n, ab[n]) for _, n in areas[:-1]))
    # where GOW2's new code lies: its longest runs of consecutive new functions
    runs, cur = [], None
    for b in sorted(info2):
        if how.get(b, 'new') == 'new':
            if cur and cur[1] == b:
                cur[1] = b + info2[b]['size']
                cur[2] += info2[b]['size']
                cur[3] += 1
            else:
                cur = [b, b + info2[b]['size'], info2[b]['size'], 1]
                runs.append(cur)
        else:
            if cur:
                cur[1] = b   # an end at the next function start (gaps are padding)
            cur = None
    runs.sort(key=lambda r: -r[2])
    print('  largest runs of new functions (start, bytes, functions):',
          '; '.join('%08x %d %d' % (r[0], r[2], r[3]) for r in runs[:12]))
    sb = collections.Counter()
    for b in info2:
        if how.get(b, 'new') == 'new':
            z = info2[b]['size']
            sb['<=64' if z <= 64 else '<=256' if z <= 256 else '<=1024' if z <= 1024 else '<=4096' if z <= 4096 else '>4096'] += z
    print('  new bytes by function size:', dict(sb))
    # GOW1 functions used more than once
    uses = collections.Counter(match.values())
    print('  distinct GOW1 partners %d; used by 2+ GOW2 functions: %d' % (len(uses), sum(1 for v in uses.values() if v > 1)))
    print('written', out)

    # per GOW1 source file: how much of its tagged code has an exact / shape copy in GOW2 (candidates for a shared
    # src/engine/ unit) -> work/gow2/share_files.tsv
    fps2 = {i['fp'] for i in info2.values()}
    sps2 = {i['sp'] for i in info2.values()}
    import re
    tag = re.compile(r'@gow1(?:-inline)?\s+([0-9a-fA-F]{8})')
    rows = []
    dirs = collections.defaultdict(lambda: [0, 0, 0])
    for d, _, files in os.walk(os.path.join(ROOT, 'src', 'gow1')):
        for fn in files:
            if not fn.endswith(('.cpp', '.h', '.inc')):
                continue
            path = os.path.join(d, fn)
            addrs = {int(m.group(1), 16) for m in tag.finditer(open(path, encoding='utf-8', errors='replace').read())}
            addrs = [a for a in addrs if a in info1]
            if not addrs:
                continue
            t = sum(info1[a]['size'] for a in addrs)
            ex = sum(info1[a]['size'] for a in addrs if info1[a]['fp'] in fps2)
            sh = sum(info1[a]['size'] for a in addrs if info1[a]['fp'] not in fps2 and info1[a]['sp'] in sps2)
            rel = os.path.relpath(path, os.path.join(ROOT, 'src', 'gow1')).replace(os.sep, '/')
            rows.append((rel, t, ex, sh))
            dd = rel.split('/')[0] if '/' in rel else '.'
            dirs[dd][0] += t
            dirs[dd][1] += ex
            dirs[dd][2] += sh
    fout = os.path.join(os.path.dirname(out), 'share_files.tsv')
    with open(fout, 'w') as f:
        f.write('file\tbytes\texact\tshape\tshared%\n')
        for rel, t, ex, sh in sorted(rows, key=lambda r: (-(r[2] + r[3]) / max(r[1], 1), -r[1])):
            f.write('%s\t%d\t%d\t%d\t%.1f\n' % (rel, t, ex, sh, 100.0 * (ex + sh) / max(t, 1)))
    full = [r for r in rows if r[2] + r[3] >= 0.95 * r[1]]
    print('  GOW1 files %d; >= 95%% of their code in GOW2 (exact/shape): %d files, %d bytes; none: %d files' % (
        len(rows), len(full), sum(r[1] for r in full), sum(1 for r in rows if r[2] + r[3] == 0)))
    print('  by directory (bytes, exact, shape):', '; '.join('%s %d %d %d' % (k, v[0], v[1], v[2])
                                                          for k, v in sorted(dirs.items(), key=lambda kv: -kv[1][0])))
    print('written', fout)


if __name__ == '__main__':
    main()
