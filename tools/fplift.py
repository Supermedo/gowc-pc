"""SuperMedo GoW Collection decomp: lift straight-line float code (the matrix / curve kind) to expressions.

usage: fplift.py gow1 <dis file> [from_addr] [to_addr]
  <dis file> is ppudis.py output. Walks the instructions in order (branches are only noted), tracking the
  float registers as expressions, the GPRs as symbols / stack addresses and the stack as memory, and prints
  every store to non-stack memory and every call with its arguments. Packed vector arguments (two floats a
  GPR, the PS3 ABI for 16-byte structs) are named a<k>.x/.y/.z/.w: r4/r5 a0, r6/r7 a1, r8/r9 a2, r10 + the
  first stack doubleword a3, then a4 ... from the caller's frame. Constants read through the TOC (r2) come
  from the ELF.
"""
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

TOC = 0x4fd8a0 + 0x50c4 + 0x8000 - 0x8000  # r2 of GOW1 code (lwz -0x50c4(r2) -> 0x4fd8a4 + ...)


def fnum(v):
    f = struct.unpack('>f', struct.pack('>I', v))[0]
    return ('%.9g' % f) + 'f'


class Lift:
    def __init__(self, elf):
        self.e = elf
        self.f = {i: ('f%d' % i) for i in range(32)}
        self.r = {i: ('r%d' % i) for i in range(32)}
        self.mem = {}        # stack offset -> expr (32-bit)
        self.frame = 0
        self.tmp = 0
        self.out = []
        self.ints = {}
        names = 'xyzw'
        for k, reg in enumerate(range(4, 11)):
            v = (k * 2)
            self.r[reg] = ('pair', 'a%d.%s' % (v // 4, names[v % 4]), 'a%d.%s' % (v // 4, names[v % 4 + 1]))

    def stack_arg(self, off):
        # caller frame +0x70.. : arg doublewords 8, 9, ... (a3.z/w, a4.x/y, ...)
        k = 14 + (off - 0x70) // 4
        names = 'xyzw'
        return 'a%d.%s' % (k // 4, names[k % 4])

    def rd(self, base, off):
        if base == 'sp':
            if off in self.mem:
                return self.mem[off]
            if self.frame and off >= self.frame + 0x70:
                return self.stack_arg(off - self.frame)
            return 'stk[0x%x]' % off
        return '%s[0x%x]' % (base, off)

    def addr(self, reg):
        v = self.r[reg]
        if isinstance(v, tuple) and v[0] == 'sp':
            return 'sp', v[1]
        if isinstance(v, tuple) and v[0] == 'ptr':
            return v[1], v[2]
        if isinstance(v, tuple) and v[0] == 'const':
            return '@', v[1]
        return str(v), 0

    def emit(self, s):
        self.out.append(s)

    def step(self, a, mn, ops, comment):
        R = self.r
        F = self.f
        def reg(s):
            return int(s.strip()[1:])
        def memop(s):
            m = re.match(r'(-?0x[0-9a-f]+|-?\d+)\((r\d+)\)', s.strip())
            return int(m.group(1), 0), int(m.group(2)[1:])
        o = [x.strip() for x in ops.split(',')] if ops else []
        if mn == 'stdu' and o[1].endswith('(r1)'):
            off, _ = memop(o[1])
            self.frame = -off
            R[1] = ('sp', 0)
            return
        if mn in ('lfs', 'lfsu'):
            off, b = memop(o[1])
            if b == 2:
                m = re.search(r'\[([0-9a-f]{8})\]', comment)
                F[reg(o[0])] = fnum(self.e.u32(int(m.group(1), 16)))
                return
            base, boff = self.addr(b)
            if base == '@':
                F[reg(o[0])] = fnum(self.e.u32(boff + off))
            else:
                F[reg(o[0])] = self.rd(base, boff + off)
            if mn == 'lfsu':
                R[b] = ('ptr', base, boff + off) if base != 'sp' else ('sp', boff + off)
            return
        if mn in ('stfs', 'stfsu', 'stfiwx'):
            if mn == 'stfiwx':
                if o[1] == '0':
                    base, boff = self.addr(reg(o[2]))
                else:
                    v1 = self.r[reg(o[1])]
                    base, boff = self.addr(reg(o[2]))
                    boff += v1[1] if isinstance(v1, tuple) and v1[0] == 'const' else 0
                off = 0
                val = F[reg(o[0])]
            else:
                off, b = memop(o[1])
                base, boff = self.addr(b)
                val = F[reg(o[0])]
                if mn == 'stfsu':
                    R[b] = ('sp', boff + off) if base == 'sp' else ('ptr', base, boff + off)
            if base == 'sp':
                self.mem[boff + off] = val
                if os.environ.get('FPLIFT_STACK'):
                    self.emit('%08x  sp[0x%x] := %s' % (a, boff + off, val))
            else:
                self.emit('%08x  %s[0x%x] = %s' % (a, base, boff + off, val))
            return
        if mn == 'fctiwz':
            F[reg(o[0])] = 'to_int(%s)' % F[reg(o[1])]
            self.ints[reg(o[0])] = 'to_int(%s)' % F[reg(o[1])]
            return
        bin_ = {'fmuls': '*', 'fadds': '+', 'fsubs': '-', 'fdivs': '/'}
        if mn in bin_:
            F[reg(o[0])] = '(%s %s %s)' % (F[reg(o[1])], bin_[mn], F[reg(o[2])])
            return
        if mn in ('fmadds', 'fmsubs', 'fnmsubs', 'fnmadds'):
            x, y, z = F[reg(o[1])], F[reg(o[2])], F[reg(o[3])]
            e = {'fmadds': 'fma(%s, %s, %s)' % (x, y, z), 'fmsubs': 'fma(%s, %s, -%s)' % (x, y, z),
                 'fnmsubs': '-fma(%s, %s, -%s)' % (x, y, z), 'fnmadds': '-fma(%s, %s, %s)' % (x, y, z)}[mn]
            F[reg(o[0])] = e
            return
        if mn in ('fmr', 'frsp'):
            F[reg(o[0])] = F[reg(o[1])]
            return
        if mn == 'fneg':
            F[reg(o[0])] = '-(%s)' % F[reg(o[1])]
            return
        if mn == 'fsqrts':
            F[reg(o[0])] = 'sqrtf(%s)' % F[reg(o[1])]
            return
        if mn in ('lwz', 'lhz', 'lbz', 'lha', 'lwzu', 'ld'):
            off, b = memop(o[1])
            if b == 2:
                m = re.search(r'= ([0-9a-f]{8})', comment)
                R[reg(o[0])] = ('const', int(m.group(1), 16)) if m else 'toc[%d]' % off
                return
            base, boff = self.addr(b)
            if mn == 'ld' and base == 'sp':
                R[reg(o[0])] = ('pair', self.rd('sp', boff + off), self.rd('sp', boff + off + 4))
                return
            if base == 'sp':
                R[reg(o[0])] = self.rd('sp', boff + off)
            else:
                R[reg(o[0])] = '%s(%s[0x%x])' % (mn, base, boff + off)
            return
        if mn in ('std', 'stw', 'sth', 'stb'):
            off, b = memop(o[1])
            base, boff = self.addr(b)
            v = R[reg(o[0])]
            if base == 'sp':
                if mn == 'std' and isinstance(v, tuple) and v[0] == 'pair':
                    self.mem[boff + off] = v[1]
                    self.mem[boff + off + 4] = v[2]
                elif mn == 'std':
                    self.mem[boff + off] = '%s.hi' % (v,)
                    self.mem[boff + off + 4] = '%s.lo' % (v,)
                else:
                    self.mem[boff + off] = v if not isinstance(v, tuple) else ('0x%x' % v[1] if v[0] == 'const' else str(v))
            else:
                vs = ('0x%x' % v[1]) if isinstance(v, tuple) and v[0] == 'const' else str(v)
                self.emit('%08x  %s %s[0x%x] = %s' % (a, mn, base, boff + off, vs))
            return
        if mn in ('mr', 'clrldi', 'extsw', 'extsh'):
            R[reg(o[0])] = R[reg(o[1])]
            return
        if mn == 'li':
            R[reg(o[0])] = ('const', int(o[1], 0))
            return
        if mn == 'lis':
            R[reg(o[0])] = ('const', (int(o[1], 0) << 16) & 0xffffffff)
            return
        if mn in ('ori', 'oris'):
            v = R[reg(o[1])]
            if isinstance(v, tuple) and v[0] == 'const':
                sh = 16 if mn == 'oris' else 0
                R[reg(o[0])] = ('const', v[1] | (int(o[2], 0) << sh))
            else:
                R[reg(o[0])] = '(%s|%s)' % (v, o[2])
            return
        if mn == 'addi':
            v = R[reg(o[1])]
            imm = int(o[2], 0)
            if isinstance(v, tuple) and v[0] == 'sp':
                R[reg(o[0])] = ('sp', v[1] + imm)
            elif isinstance(v, tuple) and v[0] == 'const':
                R[reg(o[0])] = ('const', v[1] + imm)
            elif isinstance(v, tuple) and v[0] == 'ptr':
                R[reg(o[0])] = ('ptr', v[1], v[2] + imm)
            else:
                R[reg(o[0])] = ('ptr', str(v), imm)
            return
        if mn == 'bl':
            args = []
            for i in range(3, 11):
                v = R[i]
                if isinstance(v, tuple):
                    if v[0] == 'pair':
                        v = '(%s, %s)' % (v[1], v[2])
                    elif v[0] == 'const':
                        v = '0x%x' % v[1]
                    elif v[0] == 'sp':
                        v = '&sp[0x%x]' % v[1]
                    else:
                        v = '%s+0x%x' % (v[1], v[2])
                args.append('r%d=%s' % (i, v))
            fa = ['f%d=%s' % (i, F[i]) for i in range(1, 5)]
            self.emit('%08x  CALL %s  %s  %s' % (a, comment.strip(), ' '.join(args), ' '.join(fa)))
            self.tmp += 1
            R[3] = 'ret%d' % self.tmp
            F[1] = 'fret%d' % self.tmp
            return
        if mn.startswith('b') or mn.startswith('cmp') or mn.startswith('fcmp') or mn.startswith('cror'):
            self.emit('%08x  ## %s %s %s' % (a, mn, ops, comment.strip()))
            return
        # anything else: the destination becomes opaque
        if o and o[0].startswith('r'):
            R[reg(o[0])] = '%s(%s)' % (mn, ops)
        elif o and o[0].startswith('f'):
            F[reg(o[0])] = '%s(%s)' % (mn, ops)


def main():
    game, path = sys.argv[1], sys.argv[2]
    lo = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0
    hi = int(sys.argv[4], 16) if len(sys.argv) > 4 else 1 << 32
    e = Elf(os.path.join(ROOT, 'work', 'bin', 'GOW1.elf' if game == 'gow1' else 'GOW2.elf'))
    L = Lift(e)
    rx = re.compile(r'^\s*([0-9a-f]{8}):?\s+(?:[0-9a-f]{8}\s+)?(\S+)\s*([^;]*)(;.*)?$')
    for line in open(path, encoding='utf-8'):
        m = rx.match(line.rstrip('\n'))
        if not m:
            continue
        a = int(m.group(1), 16)
        if a < lo or a >= hi:
            continue
        L.step(a, m.group(2), m.group(3).strip(), m.group(4) or '')
    print('\n'.join(L.out))


if __name__ == '__main__':
    main()
