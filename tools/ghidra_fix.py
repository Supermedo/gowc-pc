"""SuperMedo GoW Collection decomp: post-process Ghidra pseudo-C.

Ghidra keeps the TOC register in a variable across calls (ppuVar3 = &PTR_PTR_fn_00502968) and then prints
ppuVar3[-0xb9f] or *(float *)((int)uVar1 + -0x30ac). This resolves those to the global / constant they
mean, and applies our names (work/<game>/names.tsv: "addr name" lines for functions and globals).

usage: ghidra_fix.py gow1|gow2           (rewrites work/<game>/ghidra_c/*.c into work/<game>/c/*.c)
       ghidra_fix.py gow1 0016670c ...    (print fixed functions)
"""
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

ELF = {'gow1': 'GOW1.elf', 'gow2': 'GOW2.elf', 'gamesel': 'GAMESEL.elf', 'eboot': 'EBOOT.elf'}
NUM = r'(-?(?:0x[0-9a-fA-F]+|\d+))'


class Fixer:
    def __init__(self, game):
        self.e = Elf(os.path.join(ROOT, 'work', 'bin', ELF[game]))
        self.tocsym = 'PTR_PTR_fn_%08x' % self.e.toc
        self.names = {}
        for nm in ('names.tsv', 'names_src.tsv'):
            nf = os.path.join(ROOT, 'work', game, nm)
            if os.path.exists(nf):
                for l in open(nf, encoding='utf-8'):
                    l = l.split('#')[0].strip()
                    if l:
                        a, n = l.split()[:2]
                        self.names[int(a, 16)] = n
        self.opd = dict(self.e.opd_entries())
        rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]]
        for r in rows:
            if r[3] == 'import':
                self.names.setdefault(int(r[0], 16), r[4])
        self.mem_end = self.e.segs[-1][0] + len(self.e.segs[-1][1])

    def gname(self, v):
        """C expression for the address v"""
        if v in self.names:
            return '&' + self.names[v]
        if v in self.opd:
            c = self.opd[v]
            return '&desc_' + self.names.get(c, 'fn_%08x' % c)
        try:
            b = self.e.read(v, 96)
            z = b.find(b'\0')
            if z >= 2 and all(32 <= ch < 127 or ch in (9, 10) for ch in b[:z]):
                s = b[:z].decode('latin1').replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
                return '"%s"' % s
        except KeyError:
            pass
        return '&DAT_%08x' % v

    def value(self, v):
        """a 32-bit TOC slot value: an address (global/function/string) or a plain constant"""
        if 0x10000 <= v < self.mem_end:
            return self.gname(v)
        f = struct.unpack('>f', struct.pack('>I', v))[0]
        return '0x%x /*%rf*/' % (v, f) if 1e-6 < abs(f) < 1e7 else '0x%x' % v

    def slot(self, off):
        return (self.e.toc + off) & 0xffffffff

    def fix(self, text):
        arr = set(re.findall(r'(\w+) = &' + self.tocsym + ';', text))
        ints = set(re.findall(r'(\w+) = (?:ZEXT48\()?&' + self.tocsym + r'\)?;', text)) - arr
        if arr or ints:
            alias = '|'.join(sorted(arr | ints))
            # drop declarations and the assignments of the aliases
            text = re.sub(r'\n[ \t]*[\w ]+?[ \t*]+(?:' + alias + r');(?=\n)', '', text)
            text = re.sub(r'\n[ \t]*(?:' + alias + r') = (?:ZEXT48\()?&' + self.tocsym + r'\)?;', '', text)
        for a in arr:
            def rep(m):
                return '(' + self.value(self.e.u32(self.slot(4 * int(m.group(1), 0)))) + ')'
            text = re.sub(r'\b' + a + r'\[' + NUM + r'\]', rep, text)
            text = re.sub(r'\*' + a + r'\b(?!\[)', lambda m: '(' + self.value(self.e.u32(self.e.toc)) + ')', text)
        for a in ints:
            def rep_f(m):
                t, off = m.group(1).strip(), int(m.group(2), 0)
                ea = self.slot(off)
                if t == 'float':
                    return repr(struct.unpack('>f', self.e.read(ea, 4))[0]) + 'f'
                if t == 'double':
                    return repr(struct.unpack('>d', self.e.read(ea, 8))[0])
                if t.endswith('*'):   # pointer slot -> the global it points at
                    return '((%s)%s)' % (t, self.value(self.e.u32(ea)))
                return '0x%x' % self.e.u32(ea)
            text = re.sub(r'\*\(([\w ]+?\**) ?\*\)\(\(int\)' + a + r' \+ ' + NUM + r'\)', rep_f, text)
            text = re.sub(r'\(int\)' + a + r' \+ ' + NUM,
                          lambda m: '0x%08x /*toc slot*/' % self.slot(int(m.group(1), 0)), text)
        return self.rename(text)

    def rename(self, text):
        def rep_n(m):
            v = int(m.group(2), 16)
            return self.names.get(v, m.group(0))
        return re.sub(r'\b(fn|DAT|PTR_DAT|PTR_fn)_([0-9a-f]{8})\b', rep_n, text)


def main():
    game = sys.argv[1]
    f = Fixer(game)
    src = os.path.join(ROOT, 'work', game, 'ghidra_c')
    if len(sys.argv) > 2:
        for a in sys.argv[2:]:
            a = a if len(a) == 8 else '%08x' % int(a, 16)
            print(f.fix(open(os.path.join(src, a + '.c'), encoding='utf-8').read()))
        return
    dst = os.path.join(ROOT, 'work', game, 'c')
    os.makedirs(dst, exist_ok=True)
    n = 0
    for fn in os.listdir(src):
        if fn.endswith('.c'):
            open(os.path.join(dst, fn), 'w', encoding='utf-8').write(f.fix(open(os.path.join(src, fn), encoding='utf-8').read()))
            n += 1
    print('fixed', n)


if __name__ == '__main__':
    main()
