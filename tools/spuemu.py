"""SuperMedo GoW Collection decomp: a small Cell SPU interpreter for checking decompiled SPU code (reading aid).

    from spuemu import Spu
    s = Spu('work/gow1/spu/spu_004bd580.elf')
    s.ls[0x30000:0x30010] = ...          # set up local store
    s.call(0x4200, [r3, r4, r5, ...])    # runs until the function returns; result in s.reg(3)

Runs the computational instruction set (integer, shuffle, compare, float, branches) of one SPU program image.
Channels are not emulated (rdch returns 0; wrch is ignored) except the MFC: with s.main = bytearray and s.main_base
= its effective address, MFC_Cmd 0x40.. (get) / 0x20.. (put) copy MFC_Size bytes between LS and that window (other
commands, and addresses outside the window, copy nothing). Double
precision (fesd, frds, dfa/dfs/dfm, dfma/dfms/dfnms/dfnma) is IEEE double, fscrrd reads 0. Single precision follows IEEE round-to-nearest on float32 (the SPU truncates and has no
denormals/Inf/NaN: results can differ in the last bit; frest/frsqest+fi give the exact quotient here).
"""
import os
import struct
import sys

import numpy as np

np.seterr(all='ignore')

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from spudis import SpuElf, decode, sx  # noqa: E402

M32 = 0xffffffff
RET = 0x3fff0   # the return address call() plants


def f2u(x):
    return struct.unpack('>I', struct.pack('>f', np.float32(x)))[0]


def u2f(u):
    return np.float32(struct.unpack('>f', struct.pack('>I', u & M32))[0])


def s32(v):
    v &= M32
    return v - (1 << 32) if v & 0x80000000 else v


class Spu:
    def __init__(self, elf):
        e = SpuElf(elf)
        self.elf = e
        self.ls = bytearray(e.ls)
        self.r = [[0, 0, 0, 0] for _ in range(128)]
        self.count = 0
        self.trace = None
        self.main = None          # optional main memory window for DMA
        self.main_base = 0
        self.mfc = {}
        self.dma_log = []

    # ---- local store
    def lq(self, a):
        a &= 0x3fff0
        return list(struct.unpack('>4I', self.ls[a:a + 16]))

    def sq(self, a, v):
        a &= 0x3fff0
        self.ls[a:a + 16] = struct.pack('>4I', *[x & M32 for x in v])

    def w(self, a):
        return struct.unpack('>I', self.ls[a:a + 4])[0]

    def setw(self, a, v):
        self.ls[a:a + 4] = struct.pack('>I', v & M32)

    def f(self, a):
        return struct.unpack('>f', self.ls[a:a + 4])[0]

    def setf(self, a, v):
        self.ls[a:a + 4] = struct.pack('>f', v)

    def reg(self, n, slot=0):
        return self.r[n][slot]

    # ---- helpers
    @staticmethod
    def tob(v):
        return struct.pack('>4I', *[x & M32 for x in v])

    @staticmethod
    def fromb(b):
        return list(struct.unpack('>4I', bytes(b)))

    @staticmethod
    def hw(v):
        return list(struct.unpack('>8H', Spu.tob(v)))

    @staticmethod
    def fromhw(h):
        return list(struct.unpack('>4I', struct.pack('>8H', *[x & 0xffff for x in h])))

    def fop(self, a, b, fn):
        return [f2u(fn(u2f(x), u2f(y))) for x, y in zip(a, b)]

    # ---- run
    def call(self, addr, args=(), sp=0x3ff00, limit=50_000_000):
        for i, a in enumerate(args):
            if isinstance(a, (list, tuple)):
                self.r[3 + i] = list(a)
            else:
                self.r[3 + i] = [a & M32, 0, 0, 0]
        self.r[1] = [sp, 0, 0, 0]
        self.r[0] = [RET, 0, 0, 0]
        pc = addr
        n = 0
        while pc != RET:
            pc = self.step(pc)
            n += 1
            if n > limit:
                raise RuntimeError('limit')
        self.count += n
        return self.r[3][0]

    def wrch(self, ch, v):
        self.mfc[ch] = v & M32
        if ch != 21 or self.main is None:   # MFC_Cmd
            return
        lsa, ea, size = self.mfc.get(16, 0) & 0x3ffff, self.mfc.get(18, 0), self.mfc.get(19, 0)
        off = ea - self.main_base
        if size == 0 or off < 0 or off + size > len(self.main):
            self.dma_log.append(('skip', v, lsa, ea, size))
            return
        cmd = v & 0xff
        if cmd & 0x40:     # get
            self.ls[lsa:lsa + size] = self.main[off:off + size]
        elif cmd & 0x20:   # put
            self.main[off:off + size] = self.ls[lsa:lsa + size]
        self.dma_log.append((cmd, lsa, ea, size))

    def step(self, pc):
        wd = self.w(pc)
        m, ops, info = decode(wd, pc)
        if self.trace:
            self.trace(pc, m, ops)
        R = self.r
        if m in ('cflts', 'cfltu', 'csflt', 'cuflt'):
            info = {'rt': wd & 0x7f, 'ra': (wd >> 7) & 0x7f}
        rt = info.get('rt')
        ra = info.get('ra')
        rb = info.get('rb')
        rc = info.get('rc')
        imm = info.get('imm')
        A = R[ra] if ra is not None else None
        B = R[rb] if rb is not None else None
        nxt = pc + 4

        def put(v):
            R[rt] = [x & M32 for x in v]

        if m in ('nop', 'lnop', 'hbr', 'hbra', 'hbrr', 'sync', 'dsync', 'fscrwr'):
            return nxt
        # loads / stores
        if m == 'lqd':
            put(self.lq(A[0] + imm)); return nxt
        if m == 'lqx':
            put(self.lq(A[0] + B[0])); return nxt
        if m in ('lqa', 'lqr'):
            put(self.lq(info['target'])); return nxt
        if m == 'stqd':
            self.sq(A[0] + imm, R[rt]); return nxt
        if m == 'stqx':
            self.sq(A[0] + B[0], R[rt]); return nxt
        if m in ('stqa', 'stqr'):
            self.sq(info['target'], R[rt]); return nxt
        # immediates
        if m == 'il':
            put([sx(imm, 16)] * 4); return nxt
        if m == 'ilh':
            put([(imm & 0xffff) * 0x10001] * 4); return nxt
        if m == 'ilhu':
            put([(imm & 0xffff) << 16] * 4); return nxt
        if m == 'iohl':
            put([x | (imm & 0xffff) for x in R[rt]]); return nxt
        if m == 'ila':
            put([imm & 0x3ffff] * 4); return nxt
        if m == 'fsmbi':
            i16 = imm & 0xffff
            put(self.fromb([0xff if i16 & (0x8000 >> k) else 0 for k in range(16)])); return nxt
        # word integer
        if m == 'a':
            put([x + y for x, y in zip(A, B)]); return nxt
        if m == 'ai':
            put([x + imm for x in A]); return nxt
        if m == 'sf':
            put([y - x for x, y in zip(A, B)]); return nxt
        if m == 'sfi':
            put([imm - x for x in A]); return nxt
        if m == 'ah':
            put(self.fromhw([x + y for x, y in zip(self.hw(A), self.hw(B))])); return nxt
        if m == 'ahi':
            put(self.fromhw([x + imm for x in self.hw(A)])); return nxt
        if m == 'sfh':
            put(self.fromhw([y - x for x, y in zip(self.hw(A), self.hw(B))])); return nxt
        if m == 'sfhi':
            put(self.fromhw([imm - x for x in self.hw(A)])); return nxt
        if m == 'and':
            put([x & y for x, y in zip(A, B)]); return nxt
        if m == 'andc':
            put([x & ~y for x, y in zip(A, B)]); return nxt
        if m == 'andi':
            put([x & (imm & M32) for x in A]); return nxt
        if m == 'andhi':
            put(self.fromhw([x & imm for x in self.hw(A)])); return nxt
        if m == 'andbi':
            put(self.fromb([x & (imm & 0xff) for x in self.tob(A)])); return nxt
        if m == 'or':
            put([x | y for x, y in zip(A, B)]); return nxt
        if m == 'orc':
            put([x | ~y for x, y in zip(A, B)]); return nxt
        if m == 'ori':
            put([x | (imm & M32) for x in A]); return nxt
        if m == 'orhi':
            put(self.fromhw([x | imm for x in self.hw(A)])); return nxt
        if m == 'orbi':
            put(self.fromb([x | (imm & 0xff) for x in self.tob(A)])); return nxt
        if m == 'orx':
            put([A[0] | A[1] | A[2] | A[3], 0, 0, 0]); return nxt
        if m == 'xor':
            put([x ^ y for x, y in zip(A, B)]); return nxt
        if m == 'xori':
            put([x ^ (imm & M32) for x in A]); return nxt
        if m == 'xorbi':
            put(self.fromb([x ^ (imm & 0xff) for x in self.tob(A)])); return nxt
        if m == 'nor':
            put([~(x | y) for x, y in zip(A, B)]); return nxt
        if m == 'nand':
            put([~(x & y) for x, y in zip(A, B)]); return nxt
        if m == 'eqv':
            put([~(x ^ y) for x, y in zip(A, B)]); return nxt
        if m == 'cg':
            put([1 if x + y > M32 else 0 for x, y in zip(A, B)]); return nxt
        if m == 'bg':
            put([1 if y >= x else 0 for x, y in zip(A, B)]); return nxt
        if m == 'addx':
            put([x + y + (t & 1) for x, y, t in zip(A, B, R[rt])]); return nxt
        if m == 'sfx':
            put([y - x - (0 if t & 1 else 1) for x, y, t in zip(A, B, R[rt])]); return nxt
        if m in ('mpy', 'mpyu', 'mpyh', 'mpys', 'mpyhh', 'mpyhhu'):
            out = []
            for x, y in zip(A, B):
                xl, yl, xh, yh = x & 0xffff, y & 0xffff, x >> 16, y >> 16
                sxl = xl - 0x10000 if xl & 0x8000 else xl
                syl = yl - 0x10000 if yl & 0x8000 else yl
                sxh = xh - 0x10000 if xh & 0x8000 else xh
                syh = yh - 0x10000 if yh & 0x8000 else yh
                out.append({'mpy': sxl * syl, 'mpyu': xl * yl, 'mpyh': (xh * yl) << 16,
                            'mpys': (sxl * syl) >> 16, 'mpyhh': sxh * syh, 'mpyhhu': xh * yh}[m])
            put(out); return nxt
        if m == 'mpya':
            C = R[rc]
            out = []
            for x, y, z in zip(A, B, C):
                xl, yl = x & 0xffff, y & 0xffff
                xl = xl - 0x10000 if xl & 0x8000 else xl
                yl = yl - 0x10000 if yl & 0x8000 else yl
                out.append(xl * yl + z)
            R[info['rt']] = [v & M32 for v in out]; return nxt
        if m in ('mpyi', 'mpyui'):
            out = []
            for x in A:
                xl = x & 0xffff
                if m == 'mpyi':
                    xl = xl - 0x10000 if xl & 0x8000 else xl
                    out.append(xl * imm)
                else:
                    out.append(xl * (imm & 0xffff))
            put(out); return nxt
        # compares
        if m in ('ceq', 'ceqi', 'cgt', 'cgti', 'clgt', 'clgti'):
            ys = B if m in ('ceq', 'cgt', 'clgt') else [imm & M32] * 4
            out = []
            for x, y in zip(A, ys):
                if m.startswith('ceq'):
                    c = (x & M32) == (y & M32)
                elif m.startswith('cgt'):
                    c = s32(x) > s32(y)
                else:
                    c = (x & M32) > (y & M32)
                out.append(M32 if c else 0)
            put(out); return nxt
        if m in ('ceqh', 'ceqhi', 'cgth', 'cgthi', 'clgth', 'clgthi'):
            ha = self.hw(A)
            hb = self.hw(B) if m in ('ceqh', 'cgth', 'clgth') else [imm & 0xffff] * 8
            out = []
            for x, y in zip(ha, hb):
                sxv = x - 0x10000 if x & 0x8000 else x
                syv = y - 0x10000 if y & 0x8000 else y
                c = x == y if m.startswith('ceq') else (sxv > syv if m.startswith('cgt') else x > y)
                out.append(0xffff if c else 0)
            put(self.fromhw(out)); return nxt
        if m in ('ceqb', 'ceqbi', 'cgtb', 'cgtbi', 'clgtb', 'clgtbi'):
            ba = self.tob(A)
            bb = self.tob(B) if m in ('ceqb', 'cgtb', 'clgtb') else bytes([imm & 0xff] * 16)
            out = []
            for x, y in zip(ba, bb):
                sxv = x - 0x100 if x & 0x80 else x
                syv = y - 0x100 if y & 0x80 else y
                c = x == y if m.startswith('ceq') else (sxv > syv if m.startswith('cgt') else x > y)
                out.append(0xff if c else 0)
            put(self.fromb(out)); return nxt
        if m in ('fceq', 'fcgt', 'fcmeq', 'fcmgt'):
            out = []
            for x, y in zip(A, B):
                fx, fy = u2f(x), u2f(y)
                if m.startswith('fcm'):
                    fx, fy = abs(fx), abs(fy)
                c = fx == fy if m.endswith('eq') else fx > fy
                out.append(M32 if c else 0)
            put(out); return nxt
        # shifts / rotates (word)
        if m in ('shl', 'shli', 'rot', 'roti', 'rotm', 'rotmi', 'rotma', 'rotmai'):
            out = []
            for i, x in enumerate(A):
                c = (B[i] if m in ('shl', 'rot', 'rotm', 'rotma') else imm)
                x &= M32
                if m.startswith('shl'):
                    c &= 0x3f
                    out.append(0 if c > 31 else x << c)
                elif m in ('rot', 'roti'):
                    c &= 31
                    out.append(((x << c) | (x >> (32 - c))) if c else x)
                elif m in ('rotm', 'rotmi'):
                    c = (-c) & 0x3f
                    out.append(0 if c > 31 else x >> c)
                else:
                    c = (-c) & 0x3f
                    out.append((s32(x) >> min(c, 31)))
            put(out); return nxt
        if m in ('shlh', 'shlhi', 'roth', 'rothi', 'rothm', 'rothmi', 'rotmah', 'rotmahi'):
            ha = self.hw(A)
            hb = self.hw(B) if m in ('shlh', 'roth', 'rothm', 'rotmah') else [imm & 0xffff] * 8
            out = []
            for x, c in zip(ha, hb):
                if m.startswith('shl'):
                    c &= 0x1f
                    out.append(0 if c > 15 else x << c)
                elif m.startswith('roth') and not m.startswith('rothm'):
                    c &= 15
                    out.append(((x << c) | (x >> (16 - c))) if c else x)
                elif m.startswith('rothm'):
                    c = (-c) & 0x1f
                    out.append(0 if c > 15 else x >> c)
                else:
                    c = (-c) & 0x1f
                    sxv = x - 0x10000 if x & 0x8000 else x
                    out.append(sxv >> min(c, 15))
            put(self.fromhw(out)); return nxt
        # quadword shifts / rotates
        if m in ('shlqbi', 'shlqbii', 'rotqbi', 'rotqbii', 'rotqmbi', 'rotqmbii'):
            q = int.from_bytes(self.tob(A), 'big')
            c = (B[0] if not m.endswith('ii') else imm)
            if m.startswith('shl'):
                c &= 7
                q = (q << c) & ((1 << 128) - 1)
            elif m.startswith('rotqm'):
                c = (-c) & 7
                q >>= c
            else:
                c &= 7
                q = ((q << c) | (q >> (128 - c))) & ((1 << 128) - 1) if c else q
            put(self.fromb(q.to_bytes(16, 'big'))); return nxt
        if m in ('shlqby', 'shlqbyi', 'shlqbybi', 'rotqby', 'rotqbyi', 'rotqbybi', 'rotqmby', 'rotqmbyi',
                 'rotqmbybi'):
            b = self.tob(A)
            if m.endswith('bybi'):
                c = (B[0] >> 3) & 0x1f
            elif m.endswith('byi'):
                c = imm
            else:
                c = B[0]
            if m.startswith('shl'):
                c &= 0x1f
                nb = bytes(b[k + c] if k + c < 16 else 0 for k in range(16))
            elif m.startswith('rotqm'):
                c = (-c) & 0x1f
                nb = bytes(b[k - c] if k - c >= 0 else 0 for k in range(16))
            else:
                c &= 15
                nb = bytes(b[(k + c) & 15] for k in range(16))
            put(self.fromb(nb)); return nxt
        if m == 'shufb':
            C = R[rc]
            ba, bb, bc = self.tob(A), self.tob(B), self.tob(C)
            ab = ba + bb
            out = []
            for x in bc:
                if x & 0xc0 == 0x80:
                    out.append(0)
                elif x & 0xe0 == 0xc0:
                    out.append(0xff)
                elif x & 0xe0 == 0xe0:
                    out.append(0x80)
                else:
                    out.append(ab[x & 0x1f])
            R[info['rt']] = self.fromb(out); return nxt
        if m == 'selb':
            C = R[rc]
            R[info['rt']] = [((x & ~z) | (y & z)) & M32 for x, y, z in zip(A, B, C)]; return nxt
        if m in ('cbd', 'chd', 'cwd', 'cdd', 'cbx', 'chx', 'cwx', 'cdx'):
            t = (A[0] + (imm if m.endswith('d') else B[0])) & 15
            sz = {'b': 1, 'h': 2, 'w': 4, 'd': 8}[m[1]]
            t &= ~(sz - 1)
            out = list(range(0x10, 0x20))
            first = {1: 3, 2: 2, 4: 0, 8: 0}[sz]
            for k in range(sz):
                out[t + k] = first + k
            put(self.fromb(out)); return nxt
        if m in ('fsm', 'fsmh', 'fsmb'):
            v = A[0]
            if m == 'fsm':
                put([M32 if v & (8 >> k) else 0 for k in range(4)])
            elif m == 'fsmh':
                put(self.fromhw([0xffff if v & (0x80 >> k) else 0 for k in range(8)]))
            else:
                put(self.fromb([0xff if v & (0x8000 >> k) else 0 for k in range(16)]))
            return nxt
        if m in ('gb', 'gbh', 'gbb'):
            if m == 'gb':
                v = sum((A[k] & 1) << (3 - k) for k in range(4))
            elif m == 'gbh':
                v = sum((h & 1) << (7 - k) for k, h in enumerate(self.hw(A)))
            else:
                v = sum((x & 1) << (15 - k) for k, x in enumerate(self.tob(A)))
            put([v, 0, 0, 0]); return nxt
        if m == 'xsbh':
            put(self.fromhw([(h & 0xff) | (0xff00 if h & 0x80 else 0) for h in self.hw(A)])); return nxt
        if m == 'xshw':
            put([(x & 0xffff) | (0xffff0000 if x & 0x8000 else 0) for x in A]); return nxt
        if m == 'xswd':
            put([M32 if A[1] & 0x80000000 else 0, A[1], M32 if A[3] & 0x80000000 else 0, A[3]]); return nxt
        if m == 'clz':
            put([32 - (x & M32).bit_length() for x in A]); return nxt
        if m == 'cntb':
            put(self.fromb([bin(x).count('1') for x in self.tob(A)])); return nxt
        # float
        if m == 'fa':
            put(self.fop(A, B, lambda x, y: x + y)); return nxt
        if m == 'fs':
            put(self.fop(A, B, lambda x, y: x - y)); return nxt
        if m == 'fm':
            put(self.fop(A, B, lambda x, y: x * y)); return nxt
        if m in ('fma', 'fms', 'fnms'):
            C = R[rc]
            out = []
            for x, y, z in zip(A, B, C):
                p = float(u2f(x)) * float(u2f(y))
                c = float(u2f(z))
                v = p + c if m == 'fma' else (p - c if m == 'fms' else c - p)
                out.append(f2u(np.float32(v)))
            R[info['rt']] = out; return nxt
        # double precision (two doubles per register, IEEE round-to-nearest)
        if m in ('fesd', 'frds', 'dfa', 'dfs', 'dfm', 'dfma', 'dfms', 'dfnms', 'dfnma', 'fscrrd'):
            import math as _m

            def dd(v, k):
                return struct.unpack('>d', struct.pack('>Q', (v[k] << 32) | v[k + 1]))[0]

            def du(d):
                q = struct.unpack('>Q', struct.pack('>d', d))[0]
                return [q >> 32, q & M32]
            out = []
            if m == 'fscrrd':
                out = [0, 0, 0, 0]
            elif m == 'fesd':
                for k in (0, 2):
                    out += du(float(u2f(A[k])))
            elif m == 'frds':
                for k in (0, 2):
                    out += [f2u(np.float32(dd(A, k))), 0]
            else:
                T = R[rt]
                for k in (0, 2):
                    a, b = dd(A, k), dd(B, k)
                    if m == 'dfa': v = a + b
                    elif m == 'dfs': v = a - b
                    elif m == 'dfm': v = a * b
                    else:
                        t = dd(T, k)   # the target is the addend
                        if m == 'dfma': v = _m.fma(a, b, t)
                        elif m == 'dfms': v = _m.fma(a, b, -t)
                        elif m == 'dfnms': v = -_m.fma(a, b, -t)
                        else: v = -_m.fma(a, b, t)
                    out += du(v)
            put(out); return nxt
        if m == 'frest':
            put([f2u(np.float32(1.0) / u2f(x)) if u2f(x) != 0 else 0x7f7fffff for x in A]); return nxt
        if m == 'frsqest':
            put([f2u(np.float32(1.0) / np.sqrt(abs(u2f(x)))) if u2f(x) != 0 else 0x7f7fffff for x in A]); return nxt
        if m == 'fi':
            put(list(B)); return nxt   # the estimate is exact already
        if m in ('cflts', 'cfltu', 'csflt', 'cuflt'):
            i8 = (wd >> 14) & 0xff
            out = []
            for x in A:
                if m in ('cflts', 'cfltu'):
                    sc = 173 - i8
                    v = float(u2f(x)) * (2.0 ** sc)
                    if m == 'cflts':
                        v = int(v) if abs(v) < 2 ** 31 else (0x7fffffff if v > 0 else -0x80000000)
                    else:
                        v = 0 if v <= 0 else (int(v) if v < 2 ** 32 else M32)
                    out.append(v & M32)
                else:
                    sc = 155 - i8
                    v = s32(x) if m == 'csflt' else (x & M32)
                    out.append(f2u(np.float32(v / (2.0 ** sc))))
            R[info['rt']] = out; return nxt
        # branches
        if m == 'br' or m == 'bra':
            return info['target']
        if m in ('brsl', 'brasl'):
            put([nxt, 0, 0, 0]); return info['target']
        if m in ('brz', 'brnz', 'brhz', 'brhnz'):
            v = R[rt][0]
            if m in ('brhz', 'brhnz'):
                v &= 0xffff
            take = (v == 0) if m in ('brz', 'brhz') else (v != 0)
            return info['target'] if take else nxt
        if m == 'bi':
            return A[0] & 0x3fffc
        if m == 'bisl':
            t = A[0] & 0x3fffc
            put([nxt, 0, 0, 0]); return t
        if m in ('biz', 'binz', 'bihz', 'bihnz'):
            v = R[rt][0]
            if m in ('bihz', 'bihnz'):
                v &= 0xffff
            take = (v == 0) if m in ('biz', 'bihz') else (v != 0)
            return (A[0] & 0x3fffc) if take else nxt
        if m == 'rdch':
            put([0, 0, 0, 0]); return nxt
        if m in ('wrch', 'rchcnt'):
            if m == 'rchcnt':
                put([1, 0, 0, 0])
            else:
                self.wrch(ra, R[rt][0])
            return nxt
        if m in ('heq', 'heqi', 'hgt', 'hgti', 'hlgt', 'hlgti'):   # halts: an assertion failed
            a = A[0]
            b = imm if m.endswith('i') else B[0]
            if m.startswith('hl'):
                hit = (a & M32) > (b & M32)
            elif m.startswith('hgt'):
                hit = s32(a) > s32(b)
            else:
                hit = (a & M32) == (b & M32)
            if hit:
                raise RuntimeError('halt (%s) at %05x' % (m, pc))
            return nxt
        if m == 'stop' or m == 'stopd':
            raise RuntimeError('stop at %05x' % pc)
        raise NotImplementedError('%05x: %s %s' % (pc, m, ops))
