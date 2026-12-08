"""SuperMedo GoW Collection decomp: which GOW1 source files the gow2 target compiles as they are.

usage: gow2_files.py [--list] [--why]   -> src/gow2/shared_files.txt (rewritten only when it changes)

A src/gow1 .cpp file is shared when it has at least one function with a "closed" GOW2 partner (or an "open" one
checked by hand in work/gow2/pairs_manual.tsv) in
work/gow2/pairs.tsv (tools/gow2_pair.py: the same code and constants, every callee closed too, so the C++ does in
GOW2 what it does in GOW1) and every other GOW1 function tagged in it (@gow1 / @gow1-inline, functions only;
global tags do not count) has no GOW2 partner of any class: GOW1-only code, compiled in but never called by GOW2
code (a closed caller only calls closed callees). A file with a function whose GOW2 counterpart differs (open,
data, shape, near) is not shared, nor one defining a function name that src/gow2 defines (GOW2's own version).
Files of the GOW1 boot (boot/static_init.cpp, main_pc.cpp, gen/) and quarantined files never are. CMake adds the
listed files to the gow2 target (GOW2_SRC); calls from them into GOW1 files that are not listed get fatal link
stubs (tools/gow2_link_stubs.py). --why lists the files with closed code that are not shared, and why.
src/gow2/shared_extra.txt (hand-kept) adds files whose differing functions are dead code in gow2 (nothing GOW2
wires calls them: no vtable or callback table refers to them); still dropped on a name clash with src/gow2.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import progress  # noqa: E402
import srcnames  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TAG = re.compile(r'@gow1(?:-inline)?\s+([0-9a-fA-F]{8})')
NEVER = ('src/gow1/gen/', 'src/gow1/main_pc.cpp', 'src/gow1/boot/static_init.cpp', 'src/gow1/boot/static_term')


VERIFIED_OPEN = set()


def gow1_only_names(path):
    """names tagged inside "#if GOWC_GAME == 1" blocks (GOW1-only code: no clash with GOW2's own version)"""
    lines = open(path, encoding='utf-8', errors='replace').read().split(chr(10))
    keep, depth, only = [], 0, None
    for l in lines:
        t = l.strip()
        if t.startswith('#if'):
            depth += 1
            if only is None and re.match(r'#if\s+GOWC_GAME\s*==\s*1', t):
                only = depth
        elif t.startswith('#el') and only == depth:
            only = None
        elif t.startswith('#endif'):
            if only == depth:
                only = None
            depth -= 1
        keep.append(l if only is not None or 'namespace' in l else '')
    tmp = os.path.join(ROOT, 'work', 'gow2', 'gow1only.tmp')
    try:
        with open(tmp, 'w', encoding='utf-8') as fp:
            fp.write(chr(10).join(keep))
        return set(srcnames.scan_file(tmp)['gow1'].values())
    finally:
        os.remove(tmp)


def gow1_only_tags(path):
    """GOW1 addresses tagged inside "#if GOWC_GAME == 1" blocks: that code is not compiled into
    gow2, so a GOW2 partner that differs does not keep the file out (GOW2's own version lives in src/gow2)"""
    out, depth, only = set(), 0, None
    for l in open(path, encoding='utf-8', errors='replace'):
        t = l.strip()
        if t.startswith('#if'):
            depth += 1
            if only is None and re.match(r'#if\s+GOWC_GAME\s*==\s*1\b', t):
                only = depth
        elif t.startswith('#el') and only == depth:
            only = None
        elif t.startswith('#endif'):
            if only == depth:
                only = None
            depth -= 1
        elif only is not None:
            out |= {int(x, 16) for x in TAG.findall(l)}
    return out


def gow1_callees(addrs):
    """{GOW1 function: its callees} (bl targets and function descriptors loaded from the TOC)"""
    import ps3elf
    e = ps3elf.Elf(os.path.join(ROOT, 'work', 'bin', 'GOW1.elf'))
    size = {}
    for l in open(os.path.join(ROOT, 'work', 'gow1', 'functions.tsv')).readlines()[1:]:
        r = l.split('	')
        size[int(r[0], 16)] = int(r[2])
    opd = dict(e.opd_entries())   # descriptor -> code
    out = {}
    for a in addrs:
        n = size.get(a, 0)
        b = e.read(a, n)
        cs = set()
        for i in range(0, n, 4):
            w = int.from_bytes(b[i:i + 4], 'big')
            if w >> 26 == 18 and not (w & 2):
                t = (a + i + (((w & 0x03fffffc) ^ 0x02000000) - 0x02000000)) & 0xffffffff
                if not (a <= t < a + n):
                    cs.add(t)
            elif w >> 26 == 32 and (w >> 16) & 31 == 2:
                v = e.u32((e.toc + (((w & 0xffff) ^ 0x8000) - 0x8000)) & 0xffffffff)
                if v in opd:
                    cs.add(opd[v])
        out[a] = cs
    return out


def closed_gow1():
    """GOW1 functions with a closed GOW2 partner; GOW1 functions whose GOW2 partners are all of another class"""
    closed, other = set(), set()
    for l in open(os.path.join(ROOT, 'work', 'gow2', 'pairs.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        if r[3] == '-':
            continue
        (closed if r[2] == 'closed' else other).add(int(r[3], 16))
    # pairs checked by hand (work/gow2/pairs_manual.tsv) that are only "open" (a callee not verified yet) count
    # (also "near" ones, e.g. a GOW2 function whose cold tail the survey split off, checked by hand:
    # the same instructions, constants, globals (gmap) and callees)
    # as closed here: their own C++ is right for GOW2; a differing callee in a file that is not shared gets a
    # fatal link stub in gow2, so the boot stops there instead of running GOW1 code
    mp = os.path.join(ROOT, 'work', 'gow2', 'pairs_manual.tsv')
    cls = {}
    for l in open(os.path.join(ROOT, 'work', 'gow2', 'pairs.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        cls[int(r[0], 16)] = (r[2], r[3])
    if os.path.exists(mp):
        for l in open(mp, encoding='utf-8').readlines()[1:]:
            r = l.rstrip('\n').split('\t')
            if len(r) >= 2 and r[0].strip():
                b, a = int(r[0], 16), int(r[1], 16)
                # data: a differing constant the GOW1 C++ picks by GOWC_GAME, checked by hand
                if cls.get(b) in (('open', '%08x' % a), ('near', '%08x' % a), ('data', '%08x' % a)):   # near: checked by hand (b155)
                    closed.add(a)
                    VERIFIED_OPEN.add(a)
    return closed, other - closed


def shared_files(why=None):
    funcs = {int(l.split('\t')[0], 16) for l in open(os.path.join(ROOT, 'work', 'gow1', 'functions.tsv')).readlines()[1:]}
    closed, differs = closed_gow1()
    own2 = set(srcnames.scan([os.path.join(ROOT, 'src', 'gow2')], exclude=('gow2/boot/static_init.cpp',))['gow2'].values())
    skip = progress.quarantined()
    extra = set()
    xp = os.path.join(ROOT, 'src', 'gow2', 'shared_extra.txt')
    if os.path.exists(xp):
        extra = {l.split('#')[0].strip() for l in open(xp, encoding='utf-8')} - {''}
    out = []
    owned = {}
    for d, _, fs in os.walk(os.path.join(ROOT, 'src', 'gow1')):
        for f in fs:
            p = os.path.join(d, f)
            rel = os.path.relpath(p, ROOT).replace(os.sep, '/')
            if not f.endswith('.cpp') or rel.startswith(NEVER) or p in skip:
                continue
            a = {int(x, 16) for x in TAG.findall(open(p, encoding='utf-8', errors='replace').read())} & funcs
            if not (a & closed) and rel not in extra:
                continue
            if a & differs and rel not in extra:
                a -= gow1_only_tags(p)
            if a & differs and rel not in extra:
                if why is not None:
                    why[rel] = 'differs: ' + ' '.join('%08x' % x for x in sorted(a & differs)[:6])
                continue
            clash = (set(srcnames.scan_file(p)['gow1'].values()) - gow1_only_names(p)) & own2
            if clash:
                if why is not None:
                    why[rel] = 'gow2 defines ' + ' '.join(sorted(clash)[:4])
                continue
            out.append(rel)
            owned[rel] = a
    # a verified-open function's callees that are not closed must not run GOW1 code in gow2: when one is
    # defined in a shared file (a GOW1-only function there), the verified function's file is not shared
    where = {x: f for f, xs in owned.items() for x in xs}
    calls = gow1_callees({x for f, xs in owned.items() for x in xs & VERIFIED_OPEN})
    shared = set(out)
    changed = True
    while changed:
        changed = False
        for x, cs in calls.items():
            f = where[x]
            if f not in shared or f in extra:
                continue
            bad = [t for t in cs if t not in closed and where.get(t) in shared]
            if bad:
                shared.discard(f)
                changed = True
                if why is not None:
                    why[f] = 'verified %08x calls %08x (not closed, in a shared file)' % (x, bad[0])
    return sorted(shared)


def main():
    why = {} if '--why' in sys.argv else None
    files = shared_files(why)
    if '--list' in sys.argv:
        print('\n'.join(files))
    if why:
        for k in sorted(why):
            print('%s: %s' % (k, why[k]))
    dst = os.path.join(ROOT, 'src', 'gow2', 'shared_files.txt')
    text = ('# Generated by tools/gow2_files.py (do not edit): GOW1 source files whose functions are GOW2 code with all\n'
            '# callees alike ("closed" in work/gow2/pairs.tsv) or GOW1-only. CMake compiles them into gow2 too.\n'
            + ''.join(f + '\n' for f in files))
    old = open(dst, encoding='utf-8').read() if os.path.exists(dst) else None
    if old != text:
        open(dst, 'w', encoding='utf-8', newline='\n').write(text)
    print('gow2 shared files: %d%s' % (len(files), '' if old != text else ' (unchanged)'))


if __name__ == '__main__':
    main()
