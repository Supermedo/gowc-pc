"""SuperMedo GoW Collection decomp: keep the @gow2 tags of decompiled GOW1 functions that are also GOW2 code.

usage: gow2_tag.py [--apply]
  Reads work/gow2/pairs.tsv (tools/gow2_pair.py). For every GOW2 function verified equal to a decompiled (or
  SDK-replaced) GOW1 function, the GOW1 tag gets the GOW2 address on the same line:
      closed (same code and constants, every callee closed too): the GOW1 C++ is GOW2's code as it is
          // @gow1 001f3a20                 -> // @gow1 001f3a20 @gow2 00148c10
          // @gow1-inline 001f3a20          -> // @gow1-inline 001f3a20 @gow2-inline 00148c10
          // @lib gow1 0032cf04 malloc      -> // @lib gow1 0032cf04 malloc @lib gow2 003f1e00 malloc
      open (same code and constants, but a callee differs between the games): the logic is shared, the calls
      are not yet; progress.py counts these apart and gen_stubs still stubs them for gow2
          // @gow1 001f3a20                 -> // @gow1 001f3a20 @gow2-open 00148c10
          // @lib gow1 0032cf04 malloc      -> // @lib gow1 0032cf04 malloc @lib gow2-open 003f1e00 malloc
  A sync: tags of GOW2 functions that are no longer a verified partner of the GOW1 tag before them are
  removed, open/closed kinds are corrected, missing ones added (one tag per GOW2 address; SDK files first).
  A global's tag (a GOW1 data address) gets its GOW2 address when work/gow2/gmap.tsv has exactly one.
  Only tag comments change. Without --apply: a dry run that prints the changed lines and the counts. Each file
  is re-read right before it is written and patched as it is then (another front may have saved it). Idempotent.
"""
import collections
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import progress  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# @gow1 X | @gow1-inline X | @lib gow1 X name | @gow2[-inline|-open] Y | @lib gow2[-open] Y name
TOK = re.compile(r'(\s*)@(lib\s+)?(gow[12])(-inline|-open)?\s+([0-9a-fA-F]{8})(?(2)(\s+\w+)|)')


def main():
    apply = '--apply' in sys.argv
    to2 = collections.defaultdict(list)    # gow1 -> [gow2]
    cls = {}                               # gow2 -> closed | open
    for l in open(os.path.join(ROOT, 'work', 'gow2', 'pairs.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        if r[2] in ('closed', 'open') and r[4] in ('done', 'lib'):
            to2[int(r[3], 16)].append(int(r[0], 16))
            cls[int(r[0], 16)] = r[2]
    # globals: a GOW1 data address with exactly one GOW2 counterpart in the global map
    funcs1 = {int(l.split('\t')[0], 16) for l in open(os.path.join(ROOT, 'work', 'gow1', 'functions.tsv')).readlines()[1:]}
    gdata = {}
    for l in open(os.path.join(ROOT, 'work', 'gow2', 'gmap.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        if r[3] == '1':
            gdata[int(r[0], 16)] = int(r[1], 16)
    partner = {b: a for a, bs in to2.items() for b in bs}
    funcs2 = {int(l.split('\t')[0], 16) for l in open(os.path.join(ROOT, 'work', 'gow2', 'functions.tsv')).readlines()[1:]}
    skip = progress.quarantined()
    built = set(l.strip().replace(os.sep, '/') for l in open(os.path.join(ROOT, 'src', 'gow2', 'shared_files.txt'))
                if l.strip() and not l.startswith('#'))
    files = []
    for d, _, fs in os.walk(os.path.join(ROOT, 'src')):
        if os.path.basename(d) == 'gen':
            continue
        for f in fs:
            p = os.path.join(d, f)
            if f.endswith(('.cpp', '.h', '.inc')) and p not in skip:
                files.append(p)
    # one tag per GOW2 address: SDK/library files first (their @lib lines are the canonical ones; call sites
    # elsewhere repeat them), then the rest in path order
    files.sort(key=lambda p: (0 if os.sep + 'sdk' + os.sep in p else 1, p))

    def gow2_tag(lib, b, name=''):
        k = '' if cls[b] == 'closed' else '-open'
        return (' @lib gow2%s %08x%s' % (k, b, name)) if lib else (' @gow2%s %08x' % (k, b))

    def fix(line, have2, add, own=False):
        """one line: drop stale GOW2 tags, correct kinds; with add, append missing ones -> (line, changes)
        own: a src/gow2 file, whose GOW2 tags without a GOW1 tag before them are GOW2's own code (kept as is)"""
        if '//' not in line:
            return line, 0
        code, com = line.split('//', 1)
        if 'gow' not in com:
            return line, 0
        last = [None, False, '', False]   # last GOW1 address, its tag is @lib, its name, inline
        n = [0]

        def fx(m):
            lib, game, sfx, a = bool(m.group(2)), m.group(3), m.group(4) or '', int(m.group(5), 16)
            if game == 'gow1':
                last[:] = [a, lib, m.group(6) or '', sfx == '-inline']
                if not add:
                    return m.group(0)
                if a not in funcs1:   # a global's tag
                    b = gdata.get(a)
                    if b is None or ('gow2 %08x' % b) in com:
                        return m.group(0)
                    n[0] += 1
                    return m.group(0) + ' @gow2 %08x' % b
                extra = ''.join(gow2_tag(lib, b, m.group(6) or '') .replace('@gow2 ', '@gow2-inline ' if sfx == '-inline' else '@gow2 ')
                                for b in to2.get(a, ()) if b not in have2)
                have2.update(to2.get(a, ()))
                n[0] += bool(extra)
                return m.group(0) + extra
            if a not in funcs2:
                # a global's tag: after a GOW1 global's tag it follows the global map (a stale one is dropped)
                if last[0] is not None and last[0] not in funcs1 and not lib and gdata.get(last[0]) != a:
                    n[0] += 1
                    return ''
                return m.group(0)
            if own and last[0] is None:
                have2.add(a)
                return m.group(0)      # GOW2 code decompiled for GOW2
            ok = a in partner and (last[0] is None or partner[a] == last[0])
            if not ok:
                n[0] += 1
                # a @lib tag's name goes with it; after a plain @gow2 tag the next word is the comment's own text
                return ''
            want = gow2_tag(lib, a, m.group(6) or '')
            if sfx == '-inline' and cls[a] == 'closed':
                want = want.replace('@gow2 ', '@gow2-inline ')
            have2.add(a)
            if m.group(0).strip() == want.strip():
                return m.group(0)
            n[0] += 1
            return m.group(1) + want.strip()
        com2 = TOK.sub(fx, com)
        return code + '//' + com2, n[0]

    tot = collections.Counter()
    for phase in ('sync', 'add'):
        have2 = set()
        if phase == 'add':   # every GOW2 address tagged after the sync
            for p in files:
                for m in TOK.finditer(open(p, encoding='utf-8', errors='surrogateescape').read()):
                    if m.group(3) == 'gow2':
                        have2.add(int(m.group(5), 16))
        for p in files:
            text = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
            if 'gow' not in text:
                continue
            before = set(have2)
            rel = os.path.relpath(p, ROOT).replace(os.sep, '/')
            own = rel.startswith('src/gow2/')
            # GOW2 tags are only added in files the gow2 target builds; in other GOW1 files a twin is
            # kept as "@gow2-twin Y" (not counted by progress.py: gow2 has no code for it)
            add = phase == 'add' and (rel.startswith(('src/gow2/', 'src/engine/', 'src/sdk/', 'src/platform/'))
                                      or rel in built)
            res = [fix(l, have2, add, own) for l in text.split(chr(10))]
            k = sum(r[1] for r in res)
            if not k:
                continue
            tot[phase] += k
            tot[phase + ' files'] += 1
            if not apply:
                for l, (nl, c) in zip(text.split('\n'), res):
                    if c:
                        print('%s\n- %s\n+ %s' % (os.path.relpath(p, ROOT), l.strip(), nl.strip()))
                continue
            text2 = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
            if text2 != text:
                print('changed meanwhile, patched as it is now:', os.path.relpath(p, ROOT))
                have2.clear()
                have2.update(before)
                res = [fix(l, have2, add, own) for l in text2.split('\n')]
            tmp = p + '.g2tag.tmp'
            open(tmp, 'w', encoding='utf-8', errors='surrogateescape', newline='').write('\n'.join(r[0] for r in res))
            os.replace(tmp, p)
        if not apply:
            break   # the add phase depends on the synced files
    print('%s: sync %d tags in %d files; added %d lines in %d files' % (
        'applied' if apply else 'dry run (sync only)', tot['sync'], tot['sync files'], tot['add'], tot['add files']))


if __name__ == '__main__':
    main()
