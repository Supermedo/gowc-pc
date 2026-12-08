"""SuperMedo GoW Collection decomp: survey a game ELF.

usage: survey.py GOW1.elf out_dir
writes out_dir/functions.tsv (start end size kind name), imports.tsv, strings.tsv, spu/*.elf
out_dir/functions_manual.tsv (optional, checked by hand): "join<TAB>addr<TAB>note" lines drop a false function
start (a data word in .text that decodes as a bl to the middle of a function); the function before it runs on.
"""
import collections
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402


def spu_elf_size(e, va):
    """size of an embedded ELF32 SPU image = max(phdr end, shdr table end)"""
    h = e.read(va, 52)
    phoff, shoff = struct.unpack('>II', h[28:36])
    phentsize, phnum, shentsize, shnum = struct.unpack('>HHHH', h[42:50])
    end = max(shoff + shentsize * shnum, phoff + phentsize * phnum)
    for i in range(phnum):
        p = struct.unpack('>8I', e.read(va + phoff + i * phentsize, 32))
        end = max(end, p[1] + p[4])
    return end


def main(path, out):
    e = Elf(path)
    os.makedirs(out, exist_ok=True)
    slots, stubs = e.imports()
    funcs = e.functions()
    mp = os.path.join(out, 'functions_manual.tsv')
    if os.path.exists(mp):
        joins = set()
        for l in open(mp, encoding='utf-8').read().splitlines():
            r = l.split('	')
            if len(r) >= 2 and r[0] == 'join':
                joins.add(int(r[1], 16))
        merged = []
        for s, t in funcs:
            if s in joins and merged:
                merged[-1] = (merged[-1][0], t)
            else:
                merged.append((s, t))
        funcs = merged
    opd = {c for _, c in e.opd_entries()}
    with open(os.path.join(out, 'functions.tsv'), 'w') as f:
        f.write('start\tend\tsize\tkind\tname\n')
        for s, t in funcs:
            kind = 'import' if s in stubs else ('opd' if s in opd else 'local')
            name = stubs[s][2] if s in stubs else 'fn_%08x' % s
            f.write('%08x\t%08x\t%d\t%s\t%s\n' % (s, t, t - s, kind, name))
    with open(os.path.join(out, 'imports.tsv'), 'w') as f:
        f.write('stub\tlib\tnid\tname\n')
        for va, (lib, n, name) in sorted(stubs.items()):
            f.write('%08x\t%s\t%08x\t%s\n' % (va, lib, n, name))
    # strings in read-only data
    with open(os.path.join(out, 'strings.tsv'), 'w', encoding='utf-8') as f:
        for va, b, fl in e.segs:
            for m in re.finditer(rb'[\x20-\x7e\t\n]{4,}\x00', b):
                f.write('%08x\t%r\n' % (va + m.start(), m.group()[:-1].decode('latin1')))
    spu_dir = os.path.join(out, 'spu')
    os.makedirs(spu_dir, exist_ok=True)
    spus = []
    for va in e.embedded_elfs():
        n = spu_elf_size(e, va)
        open(os.path.join(spu_dir, 'spu_%08x.elf' % va), 'wb').write(e.read(va, n))
        spus.append((va, n))
    libs = collections.Counter(lib for lib, _, _ in stubs.values())
    sizes = collections.Counter()
    for s, t in funcs:
        sizes['import' if s in stubs else 'code'] += t - s
    print('%s: entry %08x toc %08x text %08x-%08x' % (os.path.basename(path), e.entry, e.toc, e.text_va, e.text_end))
    print('functions %d (opd %d, local %d, import stubs %d)' % (
        len(funcs), sum(1 for s, _ in funcs if s in opd), sum(1 for s, _ in funcs if s not in opd and s not in stubs), len(stubs)))
    print('imports by library:', dict(libs))
    unnamed = [v for v in stubs.values() if v[2].startswith(v[0] + '_')]
    print('unnamed imports %d:' % len(unnamed), ' '.join(v[2] for v in unnamed))
    print('SPU ELFs:', ', '.join('%08x (%d bytes)' % x for x in spus))
    hist = collections.Counter(min((t - s) // 4, 2000) // 50 * 50 for s, t in funcs)
    print('size histogram (insns, bucket 50):', sorted(hist.items())[:20])


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
