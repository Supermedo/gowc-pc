"""SuperMedo GoW Collection decomp: show initialized data the code refers to.

usage: data.py gow1 <addr> [count]      words at addr: hex, as float, and what they point to
       data.py gow1 --vt <addr> [count] a vtable: each entry's function (OPD descriptor -> code address)
       data.py gow1 --str <addr>        the C string at addr
Names come from work/<game>/names.tsv and names_src.tsv (decompiled code tags).
"""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf', 'gamesel': 'GAMESEL.elf', 'eboot': 'EBOOT.elf'}


def names(game):
    out = {}
    for nm in ('names.tsv', 'names_src.tsv'):
        p = os.path.join(ROOT, 'work', game, nm)
        if os.path.exists(p):
            for l in open(p, encoding='utf-8'):
                l = l.split('#')[0].strip()
                if l:
                    a, n = l.split()[:2]
                    out[int(a, 16)] = n
    return out


def describe(e, opd, nm, v):
    if v in opd:
        c = opd[v]
        return 'fn %08x %s' % (c, nm.get(c, ''))
    if v in nm:
        return nm[v]
    try:
        b = e.read(v, 64)
        z = b.find(b'\0')
        if z >= 2 and all(32 <= ch < 127 or ch in (9, 10) for ch in b[:z]):
            return repr(b[:z].decode('latin1'))
    except KeyError:
        return ''
    return ''


def main():
    game = sys.argv[1]
    e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
    opd = dict(e.opd_entries())
    nm = names(game)
    args = sys.argv[2:]
    if args[0] == '--str':
        print(repr(e.cstr(int(args[1], 16))))
        return
    vt = args[0] == '--vt'
    if vt:
        args = args[1:]
    a = int(args[0], 16)
    n = int(args[1], 0) if len(args) > 1 else (16 if vt else 8)
    for i in range(n):
        ea = a + 4 * i
        try:
            v = e.u32(ea)
        except KeyError:
            print('%08x  (not initialized data: .bss)' % ea)
            return
        f = struct.unpack('>f', struct.pack('>I', v))[0]
        fs = ('%g' % f) if 1e-6 < abs(f) < 1e7 else ''
        print('%08x +%03x  %08x  %-12s %s' % (ea, 4 * i, v, fs, describe(e, opd, nm, v)))


if __name__ == '__main__':
    main()
