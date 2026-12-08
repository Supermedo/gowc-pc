"""SuperMedo GoW Collection decomp: SPU function -> pseudo-C reading aid (not a decompiler).

usage: spulift.py <spu.elf> <func addr>

Tracks preferred-slot scalars symbolically inside straight runs of code (labels reset the state):
  lq + rotqby on the same base   -> W[addr]  (the 4 bytes at addr); & 0xff / & 0xffff become B[]/H[]
  cwd/chd/cbd + shufb + stq       -> W[addr] = v / H[addr] = v / B[addr] = v
  il/ilhu/iohl/ila                -> constants; a/ai/sf/and/or/shifts as C
Every value that is not a constant or base+offset gets a temp (tN) printed once. Branches print as gotos,
calls as call spu_X(r3, r4, ...). Vector code prints as the raw instruction.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from spudis import SpuElf, decode, sx  # noqa: E402


KEEP = set(int(x, 16) for x in os.environ.get('KEEP', '').split(',') if x)
# SKIP=a-b,...: do not lift these ranges (e.g. an early-out epilogue between a branch and its KEEP target)
SKIP = [tuple(int(y, 16) for y in x.split('-')) for x in os.environ.get('SKIP', '').split(',') if x]


class C:  # constant
    def __init__(self, v): self.v = v & 0xffffffff
    def __str__(self): return '0x%x' % self.v if self.v > 9 else str(self.v)


class L:  # base + offset (base: register name at entry / temp)
    def __init__(self, base, off=0): self.base, self.off = base, off
    def __str__(self):
        if not self.off: return self.base
        return '%s%s0x%x' % (self.base, '+' if self.off > 0 else '-', abs(self.off))


class Q:  # a quadword loaded from addr
    def __init__(self, addr): self.addr = addr
    def __str__(self): return 'Q[%s]' % self.addr


class M:  # insertion mask for a store of size at addr
    def __init__(self, size, addr): self.size, self.addr = size, addr


class Ins:  # quad with a value inserted
    def __init__(self, q, size, addr, val): self.q, self.size, self.addr, self.val = q, size, addr, val


class T:  # named temp
    def __init__(self, name, load=None): self.name, self.load = name, load
    def __str__(self): return self.name


def add(x, k):
    if isinstance(x, C): return C(x.v + k)
    if isinstance(x, L): return L(x.base, x.off + k)
    if isinstance(x, T): return L(x.name, k)
    return None


def same_base(a, b):
    return isinstance(a, L) and isinstance(b, L) and a.base == b.base


class Lifter:
    def __init__(self, e, start):
        self.e = e
        self.start = start
        self.n = 0
        self.out = []

    def fresh(self, expr, load=None):
        if load is None and not expr.startswith(('rdch', 'W[', 'B[', 'H[')):
            if expr in self.cse:
                return self.cse[expr]
        self.n += 1
        t = T('t%d' % self.n, load)
        self.out.append('    %s = %s;' % (t, expr))
        if load is None:
            self.cse[expr] = t
        return t

    def reset(self):
        self.cse = {}
        sp = getattr(self, 'R', {}).get(1)
        self.R = {i: L('r%d' % i if i > 1 else ('lr', 'sp')[i]) for i in range(128)}
        if sp is not None:
            self.R[1] = sp

    def s(self, i):
        return str(self.R[i])

    def run(self):
        e = self.e
        funcs = set(e.funcs())
        # pass 1: labels
        labels = set()
        a = self.start
        end = e.code[1]
        while a < end:
            if a != self.start and a in funcs:
                end = a
                break
            m, ops, info = decode(e.u32(a), a)
            if m in ('br', 'brz', 'brnz', 'brhz', 'brhnz') and 'target' in info:
                labels.add(info['target'])
            a += 4
        self.reset()
        a = self.start
        while a < end:
            if any(lo <= a < hi for lo, hi in SKIP):
                a += 4
                continue
            if a in labels:
                if a not in KEEP:
                    self.reset()
                self.out.append('L_%05x:' % a)
            self.step(a)
            a += 4
        return self.out

    def step(self, a):
        R = self.R
        w = self.e.u32(a)
        m, ops, info = decode(w, a)
        rt, ra, rb = info.get('rt'), info.get('ra'), info.get('rb')
        imm = info.get('imm')
        o = self.out
        if m in ('nop', 'lnop', 'hbr', 'hbra', 'hbrr', 'sync', 'dsync'):
            return
        if m == 'stop':
            o.append('    stop(0x%x);  // %05x' % (w & 0x3fff, a))
            return
        if m in ('il',): R[rt] = C(sx(imm, 16)); return
        if m == 'ila': R[rt] = C(imm); return
        if m == 'ilhu': R[rt] = C(imm << 16); return
        if m == 'ilh': R[rt] = C(imm * 0x10001); return
        if m == 'iohl':
            R[rt] = C(R[rt].v | imm) if isinstance(R[rt], C) else self.fresh('%s | 0x%x' % (R[rt], imm)); return
        if m == 'fsmbi':
            R[rt] = C(0) if imm == 0 else self.fresh('fsmbi(0x%x)' % imm); return
        if m == 'rotqmbyi' and imm == -4:
            R[rt] = ('Z', R[ra]); return
        if m == 'shlqbyi' and imm == 4 and isinstance(R[ra], tuple):
            R[rt] = R[ra][1]; return
        if (m == 'ori' and imm == 0) or (m in ('shlqbyi', 'rotqbyi') and imm == 0):
            R[rt] = R[ra]; return
        if m == 'ai':
            v = add(R[ra], imm)
            R[rt] = v if v is not None else self.fresh('%s + %d' % (R[ra], imm)); return
        if m in ('lqd', 'stqd', 'lqx', 'stqx', 'lqa', 'lqr', 'stqa', 'stqr'):
            if m in ('lqd', 'stqd'):
                addr = add(R[ra], imm)
            elif m in ('lqx', 'stqx'):
                x, y = R[ra], R[rb]
                addr = add(x, y.v) if isinstance(y, C) else add(y, x.v) if isinstance(x, C) else None
                if addr is None:
                    addr = self.fresh('%s + %s' % (x, y))
                    addr = L(addr.name)
            else:
                addr = C(info['target'])
            if addr is None:
                addr = L(self.fresh('%s + %d' % (R[ra], imm)).name)
            if m.startswith('lq'):
                R[rt] = Q(addr)
            else:
                v = R[rt]
                if isinstance(v, Ins):
                    sz = {1: 'B', 2: 'H', 4: 'W', 8: 'D'}[v.size]
                    at = v.addr
                    if isinstance(addr, L) and isinstance(at, L):
                        if at.base == addr.base:
                            at = L(at.base, addr.off - ((addr.off - at.off) % 16))
                        else:
                            at = L(addr.base, (addr.off & ~15) + (at.off & 15))
                    o.append('    %s[%s] = %s;' % (sz, at, v.val))
                else:
                    o.append('    Q[%s] = %s;  // quad store' % (addr, v))
            return
        if m in ('cbd', 'chd', 'cwd', 'cdd'):
            R[rt] = M({'cbd': 1, 'chd': 2, 'cwd': 4, 'cdd': 8}[m], add(R[ra], imm) or L(str(R[ra]), imm)); return
        if m in ('cbx', 'chx', 'cwx', 'cdx'):
            x, y = R[ra], R[rb]
            addr = add(x, y.v) if isinstance(y, C) else add(y, x.v) if isinstance(x, C) else L('(%s+%s)' % (x, y))
            R[rt] = M({'cbx': 1, 'chx': 2, 'cwx': 4, 'cdx': 8}[m], addr); return
        if m == 'shufb':
            rrt, rc = info['rt'], info['rc']
            if isinstance(R[rc], M):
                mk = R[rc]
                v = R[ra]
                R[rrt] = Ins(R[rb], mk.size, mk.addr, v)
                return
            R[rrt] = self.fresh('shufb(%s, %s, %s)' % (R[ra], R[rb], R[rc])); return
        if m in ('rotqby', 'rotqbyi'):
            q = R[ra]
            if isinstance(q, Q):
                if m == 'rotqbyi':
                    base = q.addr
                    at = add(base, imm - ((base.off if isinstance(base, (L, C)) and isinstance(base, L) else 0) & 15)) \
                        if isinstance(base, L) else add(base, imm)
                    R[rt] = self.fresh('W[%s]' % at, ('W', at)); return
                b = R[rb]
                A = q.addr
                if isinstance(b, L) and isinstance(A, L) and A.base == b.base:
                    b = L(b.base, A.off - ((A.off - b.off) % 16))
                if isinstance(b, (L, C)):
                    R[rt] = self.fresh('W[%s]' % b, ('W', b)); return
            R[rt] = self.fresh('rotqby(%s, %s)' % (R[ra], R[rb] if m == 'rotqby' else imm)); return
        if m == 'andi' and isinstance(R[ra], T) and R[ra].load and imm in (255,):
            at = add(R[ra].load[1], 3)
            R[rt] = self.fresh('B[%s]' % at); return
        if m == 'and' and (isinstance(R[rb], C) and R[rb].v == 0xffff and isinstance(R[ra], T) and R[ra].load or
                           isinstance(R[ra], C) and R[ra].v == 0xffff and isinstance(R[rb], T) and R[rb].load):
            t = R[ra] if isinstance(R[ra], T) else R[rb]
            R[rt] = self.fresh('H[%s]' % add(t.load[1], 2)); return
        bins = {'a': '+', 'and': '&', 'or': '|', 'xor': '^', 'shl': '<<', 'andc': '&~', 'mpy': '*s16', 'mpyu': '*u16',
                'mpyh': '*h'}
        if m in bins:
            if m == 'a':
                if isinstance(R[rb], C):
                    v = add(R[ra], R[rb].v)
                    if v is not None: R[rt] = v; return
                if isinstance(R[ra], C):
                    v = add(R[rb], R[ra].v)
                    if v is not None: R[rt] = v; return
            R[rt] = self.fresh('%s %s %s' % (R[ra], bins[m], R[rb])); return
        if m == 'sf':
            R[rt] = self.fresh('%s - %s' % (R[rb], R[ra])); return
        if m == 'sfi':
            R[rt] = self.fresh('%d - %s' % (imm, R[ra])); return
        ibins = {'andi': '&', 'ori': '|', 'xori': '^', 'mpyi': '*', 'mpyui': '*u'}
        if m in ibins:
            R[rt] = self.fresh('%s %s %s' % (R[ra], ibins[m], imm if abs(imm) < 10 else hex(imm & 0xffffffff)
                                              if m != 'mpyi' else imm)); return
        if m == 'shli': R[rt] = self.fresh('%s << %d' % (R[ra], imm)); return
        if m == 'rotmi': R[rt] = self.fresh('%s >> %d' % (R[ra], -imm & 63)); return
        if m == 'rotmai': R[rt] = self.fresh('(s32)%s >> %d' % (R[ra], -imm & 63)); return
        if m == 'roti': R[rt] = self.fresh('rotl(%s, %d)' % (R[ra], imm)); return
        cmps = {'ceq': '==', 'cgt': '>s', 'clgt': '>u', 'ceqi': '==', 'cgti': '>s', 'clgti': '>u', 'ceqb': '==b',
                'ceqbi': '==b', 'clgtbi': '>ub', 'cgtbi': '>sb', 'ceqh': '==h', 'ceqhi': '==h', 'clgth': '>uh',
                'clgthi': '>uh', 'cgth': '>sh', 'cgthi': '>sh'}
        if m in cmps:
            rhs = R[rb] if not m.endswith('i') else imm
            R[rt] = self.fresh('(%s %s %s) ? ~0 : 0' % (R[ra], cmps[m], rhs)); return
        if m == 'selb':
            rrt, rc = info['rt'], info['rc']
            R[rrt] = self.fresh('%s ? %s : %s' % (R[rc], R[rb], R[ra])); return
        if m in ('brz', 'brnz', 'brhz', 'brhnz'):
            cond = {'brz': '== 0', 'brnz': '!= 0', 'brhz': '== 0 (h)', 'brhnz': '!= 0 (h)'}[m]
            o.append('    if (%s %s) goto L_%05x;' % (R[rt], cond, info['target']))
            return
        if m == 'br':
            o.append('    goto L_%05x;' % info['target']); return
        if m in ('brsl', 'brasl'):
            o.append('    r3 = call spu_%05x(%s);  // %05x' % (info['target'], ', '.join(self.s(i) for i in range(3, 12)), a))
            for i in range(2, 80):
                self.R[i] = L('ret%d_%05x' % (i, a)) if i == 3 else L('clobber')
            return
        if m == 'bi':
            o.append('    %s;  // bi %s' % ('return ' + self.s(3) if ra == 0 else 'goto *' + self.s(ra), self.s(ra))); return
        if m == 'bisl':
            o.append('    r3 = call *%s(%s);' % (self.s(ra), ', '.join(self.s(i) for i in range(3, 9))))
            for i in range(2, 80):
                self.R[i] = L('ret%d_%05x' % (i, a)) if i == 3 else L('clobber')
            return
        if m in ('biz', 'binz', 'bihz', 'bihnz'):
            o.append('    if (%s %s 0) goto *%s;' % (self.s(rt), '==' if 'z' == m[-1] else '!=', self.s(ra))); return
        if m == 'wrch':
            o.append('    wrch(%s, %s);' % (ops.split(',')[0], R[rt])); return
        if m == 'rdch':
            R[rt] = self.fresh('rdch(%s)' % ops.split(', ')[1]); return
        # generic
        srcs = []
        if 'rc' in info:
            srcs = [R[info['ra']], R[info['rb']], R[info['rc']]]
            rt = info['rt']
        elif ra is not None:
            srcs = [R[ra]] + ([R[rb]] if rb is not None and imm is None and m not in (
                'fsm', 'fsmh', 'fsmb', 'gb', 'gbh', 'gbb', 'clz', 'xswd', 'xshw', 'xsbh', 'cntb', 'frest', 'frsqest',
                'fesd', 'frds', 'orx') else []) + ([imm] if imm is not None else [])
        if rt is not None:
            R[rt] = self.fresh('%s(%s)' % (m, ', '.join(str(s) for s in srcs)))
        else:
            o.append('    %s %s;' % (m, ops))


def main():
    e = SpuElf(sys.argv[1])
    a = int(sys.argv[2], 16)
    print('spu_%05x:' % a)
    for l in Lifter(e, a).run():
        print(l)


if __name__ == '__main__':
    main()
