"""SuperMedo GoW Collection decomp: Cell SPU disassembler for the embedded SPU ELFs (work/gow1/spu/*.elf).

usage: spudis.py <spu.elf> [addr|func|all] [count]
       spudis.py <spu.elf> funcs        list functions (brsl/brasl targets + entry)
Annotates: branch targets, il/ilhu/iohl/ila constants (tracked per register inside a straight run),
lqd/stqd/lqa/lqr addresses into .rodata/.data, and channel names on rdch/wrch.
"""
import struct
import sys

# ---- opcode tables (opcode value at its format's width, as in the SPU ISA)
RRR = {0x8: 'selb', 0xb: 'shufb', 0xc: 'mpya', 0xd: 'fnms', 0xe: 'fma', 0xf: 'fms'}
RI18 = {0x21: 'ila', 0x08: 'hbra', 0x09: 'hbrr'}
RI16 = {0x040: 'brz', 0x041: 'stqa', 0x042: 'brnz', 0x044: 'brhz', 0x046: 'brhnz', 0x047: 'stqr',
        0x060: 'bra', 0x061: 'lqa', 0x062: 'brasl', 0x064: 'br', 0x065: 'fsmbi', 0x066: 'brsl', 0x067: 'lqr',
        0x081: 'il', 0x082: 'ilhu', 0x083: 'ilh', 0x0c1: 'iohl'}
RI10 = {0x04: 'ori', 0x05: 'orhi', 0x06: 'orbi', 0x0c: 'sfi', 0x0d: 'sfhi', 0x14: 'andi', 0x15: 'andhi',
        0x16: 'andbi', 0x1c: 'ai', 0x1d: 'ahi', 0x24: 'stqd', 0x34: 'lqd', 0x44: 'xori', 0x45: 'xorhi',
        0x46: 'xorbi', 0x4c: 'cgti', 0x4d: 'cgthi', 0x4e: 'cgtbi', 0x4f: 'hgti', 0x5c: 'clgti', 0x5d: 'clgthi',
        0x5e: 'clgtbi', 0x5f: 'hlgti', 0x74: 'mpyi', 0x75: 'mpyui', 0x7c: 'ceqi', 0x7d: 'ceqhi', 0x7e: 'ceqbi',
        0x7f: 'heqi'}
RI8 = {0x1d8: 'cflts', 0x1d9: 'cfltu', 0x1da: 'csflt', 0x1db: 'cuflt'}
RR = {0x000: 'stop', 0x001: 'lnop', 0x002: 'sync', 0x003: 'dsync', 0x00c: 'mfspr', 0x00d: 'rdch',
      0x00f: 'rchcnt', 0x140: 'stopd', 0x10c: 'mtspr', 0x10d: 'wrch', 0x201: 'nop',
      0x040: 'sf', 0x041: 'or', 0x042: 'bg', 0x048: 'sfh', 0x049: 'nor', 0x053: 'absdb', 0x058: 'rot',
      0x059: 'rotm', 0x05a: 'rotma', 0x05b: 'shl', 0x05c: 'roth', 0x05d: 'rothm', 0x05e: 'rotmah', 0x05f: 'shlh',
      0x078: 'roti', 0x079: 'rotmi', 0x07a: 'rotmai', 0x07b: 'shli', 0x07c: 'rothi', 0x07d: 'rothmi',
      0x07e: 'rotmahi', 0x07f: 'shlhi',
      0x0c0: 'a', 0x0c1: 'and', 0x0c2: 'cg', 0x0c8: 'ah', 0x0c9: 'nand', 0x0d3: 'avgb',
      0x1b0: 'gb', 0x1b1: 'gbh', 0x1b2: 'gbb', 0x1b4: 'fsm', 0x1b5: 'fsmh', 0x1b6: 'fsmb', 0x1b8: 'frest',
      0x1b9: 'frsqest', 0x1c4: 'lqx', 0x1cc: 'rotqbybi', 0x1cd: 'rotqmbybi', 0x1cf: 'shlqbybi', 0x1d4: 'cbx',
      0x1d5: 'chx', 0x1d6: 'cwx', 0x1d7: 'cdx', 0x1d8: 'rotqbi', 0x1d9: 'rotqmbi', 0x1db: 'shlqbi',
      0x1dc: 'rotqby', 0x1dd: 'rotqmby', 0x1df: 'shlqby', 0x1f0: 'orx', 0x1f4: 'cbd', 0x1f5: 'chd', 0x1f6: 'cwd',
      0x1f7: 'cdd', 0x1f8: 'rotqbii', 0x1f9: 'rotqmbii', 0x1fb: 'shlqbii', 0x1fc: 'rotqbyi', 0x1fd: 'rotqmbyi',
      0x1ff: 'shlqbyi',
      0x240: 'cgt', 0x241: 'xor', 0x248: 'cgth', 0x249: 'eqv', 0x250: 'cgtb', 0x253: 'sumb', 0x258: 'hgt',
      0x2a5: 'clz', 0x2a6: 'xswd', 0x2ae: 'xshw', 0x2b4: 'cntb', 0x2b6: 'xsbh',
      0x2c0: 'clgt', 0x2c1: 'andc', 0x2c2: 'fcgt', 0x2c3: 'dfcgt', 0x2c4: 'fa', 0x2c5: 'fs', 0x2c6: 'fm',
      0x2c8: 'clgth', 0x2c9: 'orc', 0x2ca: 'fcmgt', 0x2cb: 'dfcmgt', 0x2cc: 'dfa', 0x2cd: 'dfs', 0x2ce: 'dfm',
      0x2d0: 'clgtb', 0x2d8: 'hlgt',
      0x35c: 'dfma', 0x35d: 'dfms', 0x35e: 'dfnms', 0x35f: 'dfnma',
      0x340: 'addx', 0x341: 'sfx', 0x342: 'cgx', 0x343: 'bgx', 0x346: 'mpyhha', 0x34e: 'mpyhhau',
      0x398: 'fscrrd', 0x3b8: 'fesd', 0x3b9: 'frds', 0x3ba: 'fscrwr', 0x3bf: 'dftsv',
      0x3c0: 'ceq', 0x3c2: 'fceq', 0x3c3: 'dfceq', 0x3c4: 'mpy', 0x3c5: 'mpyh', 0x3c6: 'mpyhh', 0x3c7: 'mpys',
      0x3c8: 'ceqh', 0x3ca: 'fcmeq', 0x3cb: 'dfcmeq', 0x3cc: 'mpyu', 0x3ce: 'mpyhhu', 0x3d0: 'ceqb',
      0x3d4: 'fi', 0x3d8: 'heq',
      0x1a8: 'bi', 0x1a9: 'bisl', 0x1aa: 'iret', 0x1ab: 'bisled', 0x1ac: 'hbr',
      0x128: 'biz', 0x129: 'binz', 0x12a: 'bihz', 0x12b: 'bihnz', 0x144: 'stqx'}
RI7 = {'roti', 'rotmi', 'rotmai', 'shli', 'rothi', 'rothmi', 'rotmahi', 'shlhi', 'rotqbii', 'rotqmbii',
       'shlqbii', 'rotqbyi', 'rotqmbyi', 'shlqbyi', 'cbd', 'chd', 'cwd', 'cdd'}
CHANNELS = {0: 'SPU_RdEventStat', 1: 'SPU_WrEventMask', 2: 'SPU_WrEventAck', 3: 'SPU_RdSigNotify1',
            4: 'SPU_RdSigNotify2', 7: 'SPU_WrDec', 8: 'SPU_RdDec', 11: 'MFC_WrMSSyncReq', 13: 'SPU_RdEventMask',
            14: 'MFC_RdTagMask', 15: 'SPU_RdMachStat', 16: 'MFC_LSA', 17: 'MFC_EAH', 18: 'MFC_EAL',
            19: 'MFC_Size', 20: 'MFC_TagID', 21: 'MFC_Cmd', 22: 'MFC_WrTagMask', 23: 'MFC_WrTagUpdate',
            24: 'MFC_RdTagStat', 25: 'MFC_RdListStallStat', 26: 'MFC_WrListStallAck', 27: 'MFC_RdAtomicStat',
            28: 'SPU_WrOutMbox', 29: 'SPU_RdInMbox', 30: 'SPU_WrOutIntrMbox'}


def sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


def r(n):
    return {0: 'lr', 1: 'sp'}.get(n, 'r%d' % n)


def decode(w, pc):
    """-> (mnemonic, operand string, info dict)"""
    rt, ra, rb = w & 0x7f, (w >> 7) & 0x7f, (w >> 14) & 0x7f
    op4, op7, op8, op9, op10, op11 = w >> 28, w >> 25, w >> 24, w >> 23, w >> 22, w >> 21
    info = {}
    if op4 in RRR:
        m = RRR[op4]
        rtt, rc = (w >> 21) & 0x7f, w & 0x7f
        info.update(rt=rtt, ra=ra, rb=rb, rc=rc)
        return m, '%s, %s, %s, %s' % (r(rtt), r(ra), r(rb), r(rc)), info
    if op7 in RI18:
        m = RI18[op7]
        if m == 'ila':
            v = (w >> 7) & 0x3ffff
            info.update(rt=rt, imm=v)
            return m, '%s, 0x%x' % (r(rt), v), info
        # hbra/hbrr: ROH(2) I16 ROL(7)
        roh, i16, rol = (w >> 23) & 3, (w >> 7) & 0xffff, w & 0x7f
        brinst = pc + (sx((roh << 7) | rol, 9) << 2)
        tgt = (sx(i16, 16) << 2) + (pc if m == 'hbrr' else 0)
        return m, '0x%x, 0x%x' % (brinst & 0x3ffff, tgt & 0x3ffff), info
    if op8 in RI10:
        m = RI10[op8]
        i10 = sx((w >> 14) & 0x3ff, 10)
        info.update(rt=rt, ra=ra, imm=i10)
        if m in ('lqd', 'stqd'):
            info['imm'] = i10 << 4
            return m, '%s, %d(%s)' % (r(rt), i10 << 4, r(ra)), info
        return m, '%s, %s, %d' % (r(rt), r(ra), i10), info
    if op9 in RI16:
        m = RI16[op9]
        i16 = (w >> 7) & 0xffff
        info.update(rt=rt, imm=i16)
        if m in ('brz', 'brnz', 'brhz', 'brhnz', 'br', 'brsl', 'lqr', 'stqr'):
            t = (pc + (sx(i16, 16) << 2)) & 0x3ffff
            info['target'] = t
            if m == 'br':
                return m, '0x%x' % t, info
            return m, '%s, 0x%x' % (r(rt), t), info
        if m in ('bra', 'brasl', 'lqa', 'stqa'):
            t = (sx(i16, 16) << 2) & 0x3ffff
            info['target'] = t
            if m == 'bra':
                return m, '0x%x' % t, info
            return m, '%s, 0x%x' % (r(rt), t), info
        return m, '%s, 0x%x' % (r(rt), i16), info
    if op10 in RI8:
        m = RI8[op10]
        i8 = (w >> 14) & 0xff
        return m, '%s, %s, %d' % (r(rt), r(ra), {'cflts': 173, 'cfltu': 173}.get(m, 155) - i8), info
    if op11 in RR:
        m = RR[op11]
        info.update(rt=rt, ra=ra, rb=rb)
        if m in RI7:
            i7 = sx(rb, 7)
            info['imm'] = i7
            if m in ('cbd', 'chd', 'cwd', 'cdd'):
                return m, '%s, %d(%s)' % (r(rt), i7, r(ra)), info
            return m, '%s, %s, %d' % (r(rt), r(ra), i7), info
        if m in ('stop', 'stopd'):
            return m, '0x%x' % (w & 0x3fff), info
        if m in ('lnop', 'nop', 'sync', 'dsync'):
            return m, '', info
        if m in ('rdch', 'rchcnt'):
            return m, '%s, %s' % (r(rt), CHANNELS.get(ra, 'ch%d' % ra)), info
        if m == 'wrch':
            return m, '%s, %s' % (CHANNELS.get(ra, 'ch%d' % ra), r(rt)), info
        if m in ('bi', 'iret'):
            return m, r(ra), info
        if m in ('bisl', 'bisled', 'biz', 'binz', 'bihz', 'bihnz'):
            return m, '%s, %s' % (r(rt), r(ra)), info
        if m == 'hbr':
            return m, '%s' % r(ra), info
        if m in ('fsm', 'fsmh', 'fsmb', 'gb', 'gbh', 'gbb', 'frest', 'frsqest', 'clz', 'xswd', 'xshw', 'xsbh',
                 'cntb', 'fesd', 'frds', 'orx', 'fscrwr'):
            return m, '%s, %s' % (r(rt), r(ra)), info
        if m == 'fscrrd':
            return m, r(rt), info
        if m in ('mfspr', 'mtspr'):
            return m, '%s, spr%d' % (r(rt), ra), info
        return m, '%s, %s, %s' % (r(rt), r(ra), r(rb)), info
    return '.long', '0x%08x' % w, info


class SpuElf:
    def __init__(self, path):
        d = open(path, 'rb').read()
        self.entry = struct.unpack('>I', d[24:28])[0]
        phoff, = struct.unpack('>I', d[28:32])
        phnum, = struct.unpack('>H', d[44:46])
        self.ls = bytearray(0x40000)
        for i in range(phnum):
            t, off, va, pa, fs, ms, fl, al = struct.unpack('>8I', d[phoff + i * 32:phoff + i * 32 + 32])
            if t == 1:
                self.ls[va:va + fs] = d[off:off + fs]
                if fl & 1:
                    self.text = (va, va + fs)
        shoff, = struct.unpack('>I', d[32:36])
        shnum, shstr = struct.unpack('>HH', d[48:52])
        sh = [struct.unpack('>10I', d[shoff + i * 40:shoff + i * 40 + 40]) for i in range(shnum)]
        so = sh[shstr][4]
        self.sections = {}
        for s in sh:
            n = d[so + s[0]:d.index(b'\0', so + s[0])].decode()
            if s[3]:
                self.sections[n] = (s[3], s[3] + s[5])
        t = self.sections.get('.text', self.text)
        self.code = (self.sections.get('.init', t)[0], self.sections.get('.fini', t)[1])

    def u32(self, a):
        return struct.unpack('>I', self.ls[a:a + 4])[0]

    def funcs(self):
        f = {self.entry}
        lo, hi = self.code
        for a in range(lo, hi, 4):
            m, _, info = decode(self.u32(a), a)
            if m in ('brsl', 'brasl') and 'target' in info:
                f.add(info['target'])
        return sorted(x for x in f if lo <= x < hi)

    def section_of(self, a):
        for n, (lo, hi) in self.sections.items():
            if lo <= a < hi:
                return n
        return None


def dis(e, start, count, names=None, stop_at_end=True):
    names = names or {}
    funcs = set(e.funcs())
    consts = {}
    out = []
    a = start
    n = 0
    while n < count and a < e.code[1]:
        if a != start and a in funcs and stop_at_end:
            break
        w = e.u32(a)
        m, ops, info = decode(w, a)
        note = ''
        rt = info.get('rt')
        if m == 'il':
            consts[rt] = sx(info['imm'], 16) & 0xffffffff
        elif m == 'ila':
            consts[rt] = info['imm']
        elif m == 'ilhu':
            consts[rt] = info['imm'] << 16
        elif m == 'ilh':
            consts[rt] = info['imm'] * 0x10001
        elif m == 'iohl' and rt in consts:
            consts[rt] |= info['imm']
        elif m == 'ai' and info['ra'] in consts:
            consts[rt] = (consts[info['ra']] + info['imm']) & 0xffffffff
        elif rt is not None and m not in ('stqd', 'stqx', 'stqa', 'stqr', 'wrch', 'brz', 'brnz', 'brhz', 'brhnz',
                                          'biz', 'binz', 'bihz', 'bihnz', 'hbr', 'hbra', 'hbrr'):
            consts.pop(rt, None)
        if m in ('il', 'ila', 'ilhu', 'iohl', 'ilh', 'ai') and rt in consts:
            v = consts[rt]
            sec = e.section_of(v)
            note = '= 0x%x' % v + (' (%s)' % sec if sec else '')
        if m in ('lqd', 'stqd') and info['ra'] in consts:
            v = (consts[info['ra']] + info['imm']) & 0x3fff0
            note = '[0x%x %s]' % (v, e.section_of(v) or '')
        if 'target' in info:
            t = info['target']
            if t in names:
                note = names[t]
            elif t in funcs and m in ('brsl', 'brasl'):
                note = 'spu_%05x' % t
            if m in ('lqr', 'lqa', 'stqr', 'stqa'):
                note = '[0x%x %s]' % (t, e.section_of(t) or '')
        if m in ('bi', 'bisl', 'br', 'bra', 'stop') or (m == 'brsl' and False):
            consts = {} if m != 'brsl' else consts
        if m in ('brsl', 'brasl', 'bisl'):
            consts = {}
        line = '  %05x: %08x  %-9s %-28s' % (a, w, m, ops)
        if note:
            line += ' ; ' + note
        out.append(line)
        a += 4
        n += 1
    return out


def main():
    e = SpuElf(sys.argv[1])
    what = sys.argv[2] if len(sys.argv) > 2 else 'funcs'
    if what == 'funcs':
        fs = e.funcs()
        for i, f in enumerate(fs):
            end = fs[i + 1] if i + 1 < len(fs) else e.code[1]
            print('%05x %5d' % (f, end - f))
        return
    if what == 'all':
        for l in dis(e, e.code[0], 1 << 20, stop_at_end=False):
            print(l)
        return
    a = int(what, 16)
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 100000
    print('spu_%05x:' % a)
    for l in dis(e, a, count):
        print(l)


if __name__ == '__main__':
    main()
