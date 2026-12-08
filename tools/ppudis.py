"""SuperMedo GoW Collection decomp: annotated PPU disassembly of one function (or address range).

usage: ppudis.py gow1|gow2 <addr|name> [count]
Annotates: call targets (import names / fn_), TOC loads (slot value, string at value), lis+addi string
addresses, and function descriptor (OPD) values.
"""
import os
import re
import struct
import sys

import capstone

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf', 'gamesel': 'GAMESEL.elf', 'eboot': 'EBOOT.elf'}


class Dis:
    def __init__(self, game):
        self.game = game
        self.e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
        self.funcs = {}
        self.names = {}
        rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]]
        for r in rows:
            self.funcs[int(r[0], 16)] = int(r[1], 16)
            self.names[int(r[0], 16)] = r[4]
        for nm in ('names.tsv', 'names_src.tsv'):   # our naming as decompilation proceeds
            nf = os.path.join(ROOT, 'work', game, nm)
            if os.path.exists(nf):
                for l in open(nf, encoding='utf-8'):
                    l = l.split('#')[0].strip()
                    if l:
                        a, n = l.split()[:2]
                        self.names[int(a, 16)] = n
        self.opd = dict((va, c) for va, c in self.e.opd_entries())
        self.md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_64 | capstone.CS_MODE_BIG_ENDIAN)
        self.md.detail = False
        self.md.skipdata = True   # jump tables inside code

    def name(self, a):
        return self.names.get(a, 'fn_%08x' % a if a in self.funcs else '%08x' % a)

    def describe(self, v):
        """what a 32-bit value points at"""
        e = self.e
        if v in self.opd:
            return 'desc->%s' % self.name(self.opd[v])
        if v in self.funcs:
            return self.name(v)
        s = e.seg_of(v)
        if not s:
            return None
        try:
            b = e.read(v, 96)
        except KeyError:
            return None
        z = b.find(b'\0')
        if z >= 3 and all(32 <= c < 127 or c in (9, 10) for c in b[:z]):
            return repr(b[:z].decode('latin1'))
        return None

    def resolve(self, a):
        n = self.names.get(a)
        if n and a in self.funcs:
            return a
        for s in self.funcs:
            pass
        return a

    def lookup(self, x):
        if re.fullmatch(r'(0x)?[0-9a-fA-F]+', x):
            return int(x, 16)
        for a, n in self.names.items():
            if n == x:
                return a
        raise SystemExit('unknown ' + x)

    def run(self, start, count=None):
        e = self.e
        end = self.funcs.get(start, start + 4 * (count or 64))
        if count:
            end = start + 4 * count
        code = e.read(start, end - start)
        regs = {}   # reg -> known constant (lis tracking)
        out = []
        out.append('%s:  ; %s  size %d' % (self.name(start), '%08x' % start, end - start))
        for ins in self.md.disasm(code, start):
            w = struct.unpack('>I', ins.bytes)[0]
            op = w >> 26
            rd, ra = (w >> 21) & 31, (w >> 16) & 31
            simm = ((w & 0xffff) ^ 0x8000) - 0x8000
            note = ''
            if op == 18:
                t = (ins.address if not (w & 2) else 0) + (((w & 0x03fffffc) ^ 0x02000000) - 0x02000000)
                note = self.name(t)
            elif op == 16:
                t = ins.address + (((w & 0xfffc) ^ 0x8000) - 0x8000)
                note = '%08x' % t
            elif op == 15:   # lis / addis
                if ra == 0:
                    regs[rd] = (w & 0xffff) << 16
                elif ra == 2:
                    regs[rd] = (e.toc + ((w & 0xffff) << 16 if (w & 0x8000) == 0 else ((w & 0xffff) << 16) - 0x100000000)) & 0xffffffff
                else:
                    regs.pop(rd, None)
            elif op == 14:   # addi / li
                if ra == 0:
                    regs[rd] = simm & 0xffffffff
                elif ra in regs:
                    v = (regs[ra] + simm) & 0xffffffff
                    regs[rd] = v
                    d = self.describe(v)
                    note = '%08x %s' % (v, d or '')
                elif ra == 2:
                    v = (e.toc + simm) & 0xffffffff
                    regs[rd] = v
                    note = 'toc+%d = %08x %s' % (simm, v, self.describe(v) or '')
                else:
                    regs.pop(rd, None)
            elif op == 24 and rd in regs:   # ori
                pass
            elif op in (32, 34, 40, 42, 48, 50, 58) and (ra == 2 or ra in regs):   # loads
                base = e.toc if ra == 2 else regs[ra]
                ea = (base + simm) & 0xffffffff
                try:
                    v = e.u32(ea) if op in (32, 58) else None
                except KeyError:
                    v = None
                if op == 58 and ra == 2:
                    v = e.u32(ea + 4) if e.u32(ea) == 0 else e.u32(ea)
                if v is not None:
                    note = '[%08x] = %08x %s' % (ea, v, self.describe(v) or '')
                    if ra == 2:
                        regs[rd] = v
                    else:
                        regs.pop(rd, None)
                else:
                    note = '[%08x]' % ea
                    regs.pop(rd, None)
            elif op in (36, 37, 38, 44, 52, 54, 62) and (ra == 2 or ra in regs):   # stores
                base = e.toc if ra == 2 else regs[ra]
                note = '[%08x]' % ((base + simm) & 0xffffffff)
            elif op in (31,) and ((w >> 1) & 0x3ff) == 444 and rd == (w >> 11) & 31:   # mr
                if rd in regs:
                    regs[ra] = regs[rd]
                else:
                    regs.pop(ra, None)
            if ins.mnemonic in ('blr', 'bctr', 'b') or ins.mnemonic.startswith('bl'):
                if ins.mnemonic.startswith('bl') and ins.mnemonic != 'blr':
                    for r in range(0, 13):
                        regs.pop(r, None)
            out.append('  %08x: %08x  %-8s %-28s %s' % (ins.address, w, ins.mnemonic, ins.op_str, ('; ' + note) if note else ''))
        return '\n'.join(out)


if __name__ == '__main__':
    d = Dis(sys.argv[1])
    a = d.lookup(sys.argv[2])
    print(d.run(a, int(sys.argv[3]) if len(sys.argv) > 3 else None))
