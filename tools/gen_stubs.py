"""SuperMedo GoW Collection decomp: link stubs for code that is not decompiled yet.

Decompiled code may call a function, or use a global, that nobody has decompiled yet. It declares it under
its original address with C linkage, in its own .cpp file:

    extern "C" u32 fn_001beabc(u32 size);          // not decompiled yet
    extern "C" bep<SpursManager> g_00810340;       // not decompiled yet

This tool scans src/ and writes src/<game>/gen/stubs.cpp with
  - fn_XXXXXXXX: a function that stops the program with "function XXXXXXXX is not decompiled yet";
  - g_XXXXXXXX: storage initialized with the original bytes of the PS3 data segment (zero for .bss), sized up
    to the next known global (at least 16 bytes, at most 64 KB), or to the size an extern declaration gives
    (`extern u8 g_006d0430[0x6c];`) when that is larger: a global whose fields the TOC also points into. Initial data that holds PS3 addresses is
    flagged: such a global must be decompiled before it is used.
Placeholders whose address is already decompiled (tagged @gow1 somewhere) are reported: the caller must
switch to the real name ("relink"). Exit status 1 if there are any.

gow2 also compiles the GOW1 files listed in src/gow2/shared_files.txt (tools/gow2_files.py). Their placeholders
carry GOW1 addresses: a g_<gow1 address> gets the initial bytes of its GOW2 counterpart (work/gow2/gmap.tsv,
tools/gow2_pair.py; zero storage and a warning when it has none), a fn_<gow1 address> a stub that names the GOW2
function (work/gow2/pairs.tsv). Placeholders already handled by gow1 (decompiled / @lib bridges) get none: when
their definition is not part of gow2, tools/gow2_link_stubs.py stubs them at link time.

usage: gen_stubs.py [gow1|gow2]   (default both)
"""
import bisect
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402
import progress  # noqa: E402

ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf', 'gamesel': 'GAMESEL.elf', 'eboot': 'EBOOT.elf'}
# src/engine (code both games share) names placeholders by their GOW1 address, like the shared GOW1 files:
# gow2 scans it with them (gow2_shared)
DIRS = {'gow1': ('src/gow1', 'src/engine'), 'gow2': ('src/gow2',)}
FN = re.compile(r'\bfn_([0-9a-f]{8})\b')
GV = re.compile(r'\bg_([0-9a-f]{8})\b')
GMAP_CHECKED = {0x006d03ec: 0x008223e4,   # gow1 -> gow2 data pairs checked by hand (see gow2_maps)
                # the render server's globals (GOW2 render_server_construct2 0x280188: base 0x7f2e3c, +0x20 the
                # scratch size): the zero-byte heuristic had them one or more words off
                0x006a0fcc: 0x007f2e54, 0x006a0fd0: 0x007f2e58, 0x006a0fd4: 0x007f2e5c, 0x006a0fd8: 0x007f2e60,
                0x006a0fdc: 0x007f2e64, 0x006a0fe0: 0x007f2e4c, 0x006a0ff0: 0x007f2e48, 0x006a0ffc: 0x007f2e50,
                # the light target (GOW1 0x142844 / GOW2 fog_view_depth2 0x2c5324 read it): the heuristic had the
                # fieldtest object 0x6b9f20
                0x00563a1c: 0x007f43b0,
                # vif_writer's marks (GOW2 data_static_init2 sets the byte flag at 0x7f0794+0x10; the vote said 0x7f0788)
                0x0069e1b4: 0x007f0794,
                # the immediate-upload / black-screen flag: GOW2 gs_black_screen_kick 0x2d65cc stores 1 to 0x8226c4
                # (TOC 0x5403e0) where GOW1 0x1dd860 stores to 0x6d0a18; the near heuristic had 0x8226bc
                # (Video.small_arena)
                0x006d0a18: 0x008226c4,
                # FadeOutput.dirty: GOW2 gs_black_screen_packets 0x268388 stores 1 to 0x56b8fc + 0x18 like GOW1
                # 0x173444 to 0x52b264 + 0x1c (GOW2's fade output has no state word; c15)
                0x0052b280: 0x0056b914}
# gow1 data whose voted GOW2 counterpart lies inside a GOW2 placeholder object, but whose layout differs or is not
# checked: kept as its own copy instead of sharing that object's storage (the hero state's offsets differ by game;
# the magic stages / flash pool are not checked)
GMAP_SEPARATE = {0x0053aaa4, 0x005622d0, 0x005624c8, 0x0069e7e8}
# GOW1 *named* globals (defined in GOW1 files gow2 does not build, so the gow2 link would give them zeroed storage,
# tools/gow2_link_stubs.py) that shared GOW1 code reads, while GOW2's own code uses the GOW2 placeholder: the named
# symbol becomes an alias of the GOW2 storage
NAMED_GOW2 = {
    # script_vm.cpp's running_hfsm (var_read 0x2a1b98, table 8) reads +0 of the behaviour setup registry; GOW2's
    # hfsm_level2 / behaviour_setup.cpp write it at 0x6b9ad8 (the rest of GOW2's registry is laid out differently)
    '_ZN4gowc4game18g_behaviour_setupsE': 0x006b9ad8,
    # combat_moves.cpp's creature_ai_table_free (0x18624) frees into entity pool 1 (0x575200[1])
    '_ZN4gowc4game18g_creature_ai_poolE': 0x00575204,
}
# gow1 data with no GOW2 counterpart (GOW2 keeps the view's two packets in the view, not in globals): own zero storage
# the GOW1 fade output as a whole (FadeOutput 0x52b264): GOW2's is laid out differently (no state word: clock 0x56b8fc,
# colour 0x56b900.., dirty 0x56b914) and kept in separate placeholders; the vote's 0x56b8f8 is not its start (c15)
GMAP_NONE = {0x006a0ff4, 0x006a0ff8, 0x0052b264}
GVSZ = re.compile(r'\bg_([0-9a-f]{8})\[(0x[0-9a-fA-F]+|[0-9]+)\]')
# a shared file's array whose length differs by game: extern be<u32> g_X[GOWC_PICK(gow1 count, gow2 count)];
# gow2 gets the GOW2 length in bytes as its size (gow1 keeps sizing it up to the next GOW1 global)
GVPICK = re.compile(r'(u64|u32|s32|u16|s16|float)?>?\s+g_([0-9a-f]{8})\[GOWC_PICK\(\s*(0x[0-9a-fA-F]+|[0-9]+)\s*,\s*(0x[0-9a-fA-F]+|[0-9]+)\s*\)\]')
PICKED = set()   # those arrays (their GOW2 size covers no other GOW1 placeholder)
PICK_ELEM = {'u64': 8, 'u32': 4, 's32': 4, 'float': 4, 'u16': 2, 's16': 2}


IMPL = re.compile(r'@sdk\s+(\w+)')


def sdk_names(game):
    """PS3 system functions the game imports, and the ones implemented in src/ (tagged @sdk name)"""
    names = {'sys_time_get_timebase_frequency'}
    for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        if r[3] == 'import':
            names.add(r[4])
    impl = set()
    for dp, _, files in os.walk(os.path.join(ROOT, 'src')):
        for f in files:
            if f.endswith(('.cpp', '.h')):
                impl.update(IMPL.findall(open(os.path.join(dp, f), encoding='utf-8', errors='replace').read()))
    return names, impl


def gow2_shared():
    """files whose placeholders carry GOW1 addresses in gow2: src/engine and src/gow2/shared_files.txt"""
    out = []
    for dp, _, files in os.walk(os.path.join(ROOT, 'src', 'engine')):
        out += [os.path.join(dp, f) for f in files if f.endswith(('.cpp', '.h', '.inc'))]
    p = os.path.join(ROOT, 'src', 'gow2', 'shared_files.txt')
    if os.path.exists(p):
        out += [os.path.join(ROOT, *l.strip().split('/')) for l in open(p, encoding='utf-8')
                if l.strip().startswith('src/')]
    return out


def scan(game, paths=None):
    """placeholders used in the game's directories, or (paths given) in those files only"""
    fns, gvs, sdk, sizes = {}, {}, set(), {}
    skip = progress.quarantined()
    names, _ = sdk_names(game)
    word = re.compile(r'(' + '|'.join(sorted(names, key=len, reverse=True)) + r')\s*\(')
    if paths is None:
        paths = []
        for d in DIRS[game]:
            for dp, _, files in os.walk(os.path.join(ROOT, d)):
                if os.path.basename(dp) == 'gen':
                    continue
                paths += [os.path.join(dp, f) for f in files if f.endswith(('.cpp', '.h', '.inc'))]
    for p in paths:
        if os.path.normcase(p) in skip or not os.path.exists(p):
            continue
        for i, l in enumerate(open(p, encoding='utf-8', errors='replace')):
            code = l.split('//')[0]
            for m in FN.finditer(code):
                fns.setdefault(int(m.group(1), 16), []).append('%s:%d' % (os.path.relpath(p, ROOT), i + 1))
            if 'extern' in code:
                for m in GVSZ.finditer(code):
                    sizes[int(m.group(1), 16)] = max(sizes.get(int(m.group(1), 16), 0), int(m.group(2), 0))
                if game == 'gow2':
                    for m in GVPICK.finditer(code):
                        n = int(m.group(4), 0) * PICK_ELEM.get(m.group(1) or '', 1)
                        sizes[int(m.group(2), 16)] = max(sizes.get(int(m.group(2), 16), 0), n)
                        PICKED.add(int(m.group(2), 16))
            for m in GV.finditer(code):
                gvs.setdefault(int(m.group(1), 16), []).append('%s:%d' % (os.path.relpath(p, ROOT), i + 1))
            sdk.update(word.findall(code))
    return fns, gvs, sdk, sizes


def gow2_maps():
    """GOW1 -> GOW2: functions (pairs.tsv partners) and data addresses (the most voted TOC partner)"""
    fmap, gmap = {}, {}
    p = os.path.join(ROOT, 'work', 'gow2', 'pairs.tsv')
    if os.path.exists(p):
        for l in open(p).readlines()[1:]:
            r = l.rstrip('\n').split('\t')
            if r[3] != '-' and r[2] in ('closed', 'open', 'data', 'shape', 'near'):
                fmap.setdefault(int(r[3], 16), int(r[0], 16))
    p = os.path.join(ROOT, 'work', 'gow2', 'gmap.tsv')
    if os.path.exists(p):
        for l in open(p).readlines()[1:]:
            r = l.rstrip('\n').split('\t')
            gmap[int(r[0], 16)] = int(r[1], 16)
    # pairs checked by hand in both games' code that the TOC vote misses (else a shared GOW1 file keeps its own
    # storage beside the GOW2 one): 0x6d03ec "every class paused" = GOW2 0x8223e4 (class_registry_resume_all
    # 0x42af34 stores there: the world never resumed after a death)
    gmap.update(GMAP_CHECKED)
    for a in GMAP_NONE:
        gmap.pop(a, None)
    return fmap, gmap


def main():
    games = sys.argv[1:] or ['gow1', 'gow2']
    bad = 0
    done = progress.tags(skip=progress.quarantined())
    # @lib replacements are often written under their fn_ name itself (a C-linkage bridge): no stub for them
    libdone = progress.tags(lib=True, skip=progress.quarantined())
    for game in games:
        fns, gvs, sdk, sizes = scan(game)
        # gow2: placeholders of the shared GOW1 files (GOW1 addresses)
        fns1, gvs1, sdk1, sizes1 = scan(game, gow2_shared()) if game == 'gow2' else ({}, {}, set(), {})
        sdk |= sdk1
        fmap, gmap = gow2_maps() if game == 'gow2' else ({}, {})
        if game == 'gow2':
            # a GOW2 tag only defines the symbol in gow2 when its file is built into gow2 (src/gow2, src/engine,
            # src/sdk, src/platform, the shared GOW1 files): a @gow2 global tag in another GOW1 file is not
            built = set(os.path.normcase(f) for f in gow2_shared())
            for top in ('gow2', 'sdk', 'platform'):
                for dp, _, files in os.walk(os.path.join(ROOT, 'src', top)):
                    built |= {os.path.normcase(os.path.join(dp, f)) for f in files}
            unbuilt = set()
            for dp, _, files in os.walk(os.path.join(ROOT, 'src')):
                unbuilt |= {os.path.normcase(os.path.join(dp, f)) for f in files} - built
            done = dict(done)
            q = progress.quarantined()

            class Skip:
                def __contains__(self, f):
                    return f in unbuilt or f in q
            done['gow2'] = progress.tags(skip=Skip())['gow2']
        _, impl = sdk_names(game)
        e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
        data_lo = min(s[0] for s in e.segs if s[0] >= 0x480000)
        mem_end = max(s[0] + len(s[1]) for s in e.segs)
        # known global starts: TOC slot targets in the data range, placeholders, decompiled globals
        starts = set(gvs) | {a for a in done[game] if a >= data_lo} | {gmap[a] for a in gvs1 if a in gmap}
        toc_lo = e.toc - 0x8000
        for off in range(0, 0x10000, 4):
            try:
                v = e.u32(toc_lo + off)
            except KeyError:
                continue
            if data_lo <= v < mem_end:
                starts.add(v)
        starts = sorted(starts)
        for a in sorted(set(fns) & done[game]):
            print('relink: fn_%08x is decompiled; update %s' % (a, ', '.join(fns[a][:4])))
            bad += 1
        for a in sorted(set(gvs) & done[game]):
            print('relink: g_%08x is decompiled; update %s' % (a, ', '.join(gvs[a][:4])))
            bad += 1
        out = ['// Generated by tools/gen_stubs.py from the fn_/g_ placeholders used in src/. Do not edit.',
               '// Functions here are not decompiled yet; globals hold the original PS3 initial bytes.',
               '#include "gowc/arena.h"', '', 'extern "C" {', '']
        for a in sorted(set(fns) - done[game] - libdone[game]):
            out.append('[[noreturn]] void fn_%08x() { gowc::not_decompiled(0x%08x); }' % (a, a))
        fn1 = sorted(set(fns1) - done['gow1'] - libdone['gow1'] - set(fns))
        if fn1:
            out.append('// shared GOW1 files: named by their GOW1 address, stopping with the GOW2 one')
        for a in fn1:
            out.append('[[noreturn]] void fn_%08x() { gowc::not_decompiled(0x%08x); }   // gow1 %08x' % (
                a, fmap.get(a, a), a))
        out.append('')
        for n in sorted(sdk - impl):
            out.append('void %s() { gowc::not_implemented("%s"); }' % (n, n))
        out.append('')
        flagged = []
        aliases = []
        unmapped = []

        def storage(name, a, size_hint, note='', cap=0x10000):
            i = bisect.bisect_right(starts, a)
            nxt = starts[i] if i < len(starts) else a + 0x100
            size = max(16, min(nxt - a, 0x10000, cap), size_hint)
            raw = bytearray(size)
            ptrs = 0
            for k in range(0, size, 4):
                try:
                    w = e.read(a + k, 4)
                except KeyError:
                    break
                raw[k:k + 4] = w
                v = int.from_bytes(w, 'big')
                if 0x10000 <= v < mem_end:
                    ptrs += 1
            if ptrs:
                flagged.append(a)
            if any(raw):
                body = ','.join('0x%02x' % b for b in raw.rstrip(b'\0'))
                out.append('alignas(16) unsigned char %s[0x%x] = {%s};%s%s' % (
                    name, size, body, '  // WARNING: holds PS3 addresses' if ptrs else '', note))
            else:
                out.append('alignas(16) unsigned char %s[0x%x];%s' % (name, size, note))
            return size

        span_end, span_at = 0, 0   # the placeholder whose declared size covers the next ones
        spans2 = []   # gow2 placeholders with a declared size: (start, end of storage)
        own2 = []     # every gow2 placeholder's storage: (start, size)
        for a in sorted(set(gvs) - done[game]):
            if a < span_end:   # inside an earlier placeholder's storage: the same bytes, by another name
                aliases.append('asm(".globl g_%08x\\n.set g_%08x, g_%08x+0x%x");' % (a, a, span_at, a - span_at))
                continue
            size = storage('g_%08x' % a, a, sizes.get(a, 0))
            own2.append((a, size))
            if sizes.get(a, 0) > 16:
                span_end, span_at = a + size, a
                spans2.append((a, a + size))
        gv1 = sorted(set(gvs1) - done['gow1'])
        clash = [a for a in gv1 if a in gvs] + [a for a in fn1 if a in fns]
        if clash:
            print('ERROR: a GOW1 placeholder name of a shared file is also a GOW2 one:', ' '.join('%08x' % a for a in clash))
            bad += 1
        if gv1:
            out.append('// shared GOW1 files: g_<gow1 address> with the bytes of its GOW2 counterpart (work/gow2/gmap.tsv)')
        span_end, span_at = 0, 0
        gbases = sorted(gmap)
        e1 = Elf(os.path.join(ROOT, 'work', 'bin', ELF['gow1'])) if gv1 else None
        starts1 = set(gvs1) | set(done['gow1'])
        if e1 is not None:
            for off in range(0, 0x10000, 4):
                try:
                    v = e1.u32(e1.toc - 0x8000 + off)
                except KeyError:
                    continue
                if 0x400000 <= v:
                    starts1.add(v)
        starts1 = sorted(starts1)
        g2own = set(gvs) - done[game]   # gow2-domain placeholders (GOW2 addresses)
        for a in gv1:
            if a in gvs:
                continue
            if gmap.get(a) in g2own:
                # the same GOW2 global under its GOW1 name (a shared file) and its GOW2 name (src/gow2): one storage
                aliases.append('asm(".globl g_%08x\\n.set g_%08x, g_%08x");   // gow1 %08x = gow2 %08x' % (
                    a, a, gmap[a], a, gmap[a]))
                continue
            if a < span_end:
                aliases.append('asm(".globl g_%08x\\n.set g_%08x, g_%08x+0x%x");' % (a, a, span_at, a - span_at))
                continue
            if a not in gmap and a not in GMAP_NONE and e1 is not None:
                # inside a mapped object (a constant pool / table reached through a base and an offset): the same
                # offset from the base's counterpart, when the bytes there are equal in both games
                i = bisect.bisect_right(gbases, a) - 1
                if i >= 0 and a - gbases[i] < 0x1000:
                    b2 = gmap[gbases[i]] + (a - gbases[i])
                    n = max(16, sizes1.get(a, 0), 0x40)
                    try:
                        if e1.read(a, n) == e.read(b2, n):
                            gmap[a] = b2
                    except KeyError:
                        pass
                if gmap.get(a) in g2own:
                    # the heuristic's counterpart is a GOW2 placeholder too: one storage (these
                    # were separate copies of the same GOW2 bytes, like 0x6d03ec was)
                    aliases.append('asm(".globl g_%08x\\n.set g_%08x, g_%08x");   // gow1 %08x = gow2 %08x (near %08x)' % (
                        a, a, gmap[a], a, gmap[a], gbases[i]))
                    continue
            k = bisect.bisect_right(spans2, (gmap.get(a, -1), 1 << 40)) - 1
            if a in gmap and a not in GMAP_SEPARATE and k >= 0 and spans2[k][0] < gmap[a] < spans2[k][1]:
                # inside a GOW2 placeholder's declared object (g_00577c30, the game flow block):
                # the same bytes, so the same storage
                aliases.append('asm(".globl g_%08x\\n.set g_%08x, g_%08x+0x%x");   // gow1 %08x = gow2 %08x' % (
                    a, a, spans2[k][0], gmap[a] - spans2[k][0], a, gmap[a]))
                continue
            if a in gmap:
                # no larger than the GOW1 object (up to the next known GOW1 global)
                j = bisect.bisect_right(starts1, a)
                cap = max(16, sizes1.get(a, 0), (starts1[j] - a) if j < len(starts1) else 0x100)
                # GOW2's object a little larger (a gzip blob that grew: the built-in effects, b69): its own extent
                i2 = bisect.bisect_right(starts, gmap[a])
                ext2 = (starts[i2] - gmap[a]) if i2 < len(starts) else 0
                cap1 = cap
                if cap < ext2 <= 2 * cap + 0x100:
                    cap = ext2
                size = storage('g_%08x' % a, gmap[a], sizes1.get(a, 0), '   // gow1 %08x = gow2 %08x' % (a, gmap[a]), cap)
                size = min(size, cap1)   # GOW1 placeholders past the GOW1 object are not inside this storage
            else:
                unmapped.append(a)
                size = max(16, sizes1.get(a, 0))
                out.append('alignas(16) unsigned char g_%08x[0x%x];   // gow1 %08x: no GOW2 counterpart known (zero)' % (
                    a, size, a))
            if sizes1.get(a, 0) > 16 and a not in PICKED:
                span_end, span_at = a + size, a
        if game == 'gow2':
            for name, b2 in sorted(NAMED_GOW2.items()):
                at = [(st, sz) for st, sz in own2 if st <= b2 < st + sz]
                if at:
                    st = at[-1][0]
                    aliases.append('asm(".globl %s\\n.set %s, g_%08x+0x%x");   // gow2 %08x (NAMED_GOW2)' % (
                        name, name, st, b2 - st, b2))
                else:
                    storage(name, b2, 16, '   // gow2 %08x (NAMED_GOW2; no GOW2 placeholder holds it)' % b2)
        out += ['', '}  // extern "C"', ''] + aliases + ['']
        gdir = os.path.join(ROOT, 'src', game, 'gen')
        os.makedirs(gdir, exist_ok=True)
        dst = os.path.join(gdir, 'stubs.cpp')
        tmp = dst + '.%d.tmp' % os.getpid()
        open(tmp, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
        os.replace(tmp, dst)   # several people may regenerate it at once
        print('%s: %d function stubs, %d global placeholders, %d PS3 functions not implemented%s' % (
            game, len(set(fns) - done[game]) + len(fn1), len(set(gvs) - done[game]) + len(gv1), len(sdk - impl),
            (' (%d hold PS3 addresses: %s)' % (len(flagged), ' '.join('g_%08x' % a for a in flagged[:8]))) if flagged else ''))
        if game == 'gow2' and (fns1 or gvs1):
            print('  of them from %d shared GOW1 files: %d functions, %d globals (%d without a GOW2 counterpart: %s)' % (
                len(gow2_shared()), len(fn1), len(gv1), len(unmapped), ' '.join('g_%08x' % a for a in unmapped[:8])))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
