"""SuperMedo GoW Collection decomp: PS3 PPU ELF reader (segments, OPD, imports, functions).

Used by survey.py, the Ghidra export scripts and the disassembly tools.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nid_names  # noqa: E402


class Elf:
    def __init__(self, path):
        self.path = path
        self.d = d = open(path, 'rb').read()
        self.entry = struct.unpack('>Q', d[0x18:0x20])[0]
        phoff = struct.unpack('>Q', d[0x20:0x28])[0]
        phnum = struct.unpack('>H', d[0x38:0x3a])[0]
        self.phdrs = []
        for i in range(phnum):
            self.phdrs.append(struct.unpack('>IIQQQQQQ', d[phoff + i * 56:phoff + i * 56 + 56]))
        self.segs = []   # (va, bytes incl. bss, flags)
        for t, f, off, va, pa, fs, ms, al in self.phdrs:
            if t == 1 and ms:
                self.segs.append((va, d[off:off + fs] + bytes(ms - fs), f))
        shoff = struct.unpack('>Q', d[0x28:0x30])[0]
        shnum = struct.unpack('>H', d[0x3c:0x3e])[0]
        self.sections = []  # (index, va, off, size, flags, type)
        for i in range(shnum):
            name, typ, flags, addr, off, size = struct.unpack('>IIQQQQ', d[shoff + i * 64:shoff + i * 64 + 40])
            self.sections.append((i, addr, off, size, flags, typ))
        self.text_va, self.text_end = self.segs[0][0], self.segs[0][0] + len(self.segs[0][1])
        self.toc = self.u32(self.entry + 4)
        self._imports = None

    # ---- memory access by virtual address
    def seg_of(self, va):
        for s in self.segs:
            if s[0] <= va < s[0] + len(s[1]):
                return s
        return None

    def read(self, va, n):
        s = self.seg_of(va)
        if not s:
            raise KeyError(hex(va))
        o = va - s[0]
        return s[1][o:o + n]

    def u8(self, va):
        return self.read(va, 1)[0]

    def u16(self, va):
        return struct.unpack('>H', self.read(va, 2))[0]

    def u32(self, va):
        return struct.unpack('>I', self.read(va, 4))[0]

    def cstr(self, va, maxlen=512):
        b = self.read(va, maxlen)
        return b[:b.find(b'\0')].decode('latin1') if b'\0' in b else b.decode('latin1')

    def is_code(self, va):
        return self.text_va <= va < self.text_end

    def section_at(self, va):
        for i, a, off, size, flags, typ in self.sections:
            if a <= va < a + size:
                return i, a, size
        return None

    # ---- OPD: the section holding the entry descriptor; descriptors are {u32 code, u32 toc}
    def opd_range(self):
        i, a, size = self.section_at(self.entry)
        return a, a + size

    def opd_entries(self):
        a, e = self.opd_range()
        out = []
        for va in range(a, e, 8):
            code, toc = struct.unpack('>II', self.read(va, 8))
            if toc == self.toc and self.is_code(code):
                out.append((va, code))
        return out

    # ---- imports: proc_prx_param (phdr type 0x60000002) -> libstub table; stubs in .sceStub.text
    def imports(self):
        if self._imports is not None:
            return self._imports
        names = {nid_names.nid(n): n for n in nid_names.NAMES}
        pp = next(p[3] for p in self.phdrs if p[0] == 0x60000002)
        stub_s, stub_e = self.u32(pp + 24), self.u32(pp + 28)
        slots = {}   # slot va -> (lib, nid, name)
        s = stub_s
        while s < stub_e:
            size = self.u8(s)
            nfunc = self.u16(s + 6)
            lib = self.cstr(self.u32(s + 0x10))
            nids, slot = self.u32(s + 0x14), self.u32(s + 0x18)
            for k in range(nfunc):
                n = self.u32(nids + 4 * k)
                slots[slot + 4 * k] = (lib, n, names.get(n, '%s_%08X' % (lib, n)))
            s += size
        # stub code: li r12,0 / oris r12,r12,hi / lwz r12,lo(r12) / ... / bctr  (32 bytes each)
        stubs = {}
        for i, a, off, size, flags, typ in self.sections:
            if not (flags & 4) or size > 0x10000 or size % 32:
                continue
            for va in range(a, a + size, 32):
                w = struct.unpack('>8I', self.read(va, 32))
                if w[0] >> 26 == 14 and w[1] >> 26 == 25 and w[2] >> 26 == 32 and w[7] == 0x4e800420:
                    slot = ((w[1] & 0xffff) << 16) + (((w[2] & 0xffff) ^ 0x8000) - 0x8000)
                    if slot in slots:
                        stubs[va] = slots[slot]
        self._imports = (slots, stubs)
        return self._imports

    # ---- functions: OPD targets + bl targets (+ tail-call b targets outside the caller), iterated
    def functions(self):
        starts = set(c for _, c in self.opd_entries())
        slots, stubs = self.imports()
        starts |= set(stubs)
        text = self.segs[0][1]
        n = (self.text_end - self.text_va) // 4
        words = struct.unpack('>%dI' % n, text[:4 * n])
        bls = []
        for i, w in enumerate(words):
            if w >> 26 == 18:
                a = self.text_va + 4 * i
                t = (a if not (w & 2) else 0) + (((w & 0x03fffffc) ^ 0x02000000) - 0x02000000)
                if self.is_code(t):
                    bls.append((a, t, w & 1))
        starts |= set(t for a, t, lk in bls if lk)
        # tail calls: unconditional b whose target lies outside [current func start, next start)
        for _ in range(3):
            ss = sorted(starts)
            import bisect
            added = 0
            for a, t, lk in bls:
                if lk:
                    continue
                k = bisect.bisect_right(ss, a) - 1
                if k < 0:
                    continue
                lo = ss[k]
                hi = ss[k + 1] if k + 1 < len(ss) else self.text_end
                if not (lo <= t < hi) and t not in starts:
                    # only accept if the instruction before target ends a function (blr/b/bctr) or target is aligned to 16
                    prev = words[(t - self.text_va) // 4 - 1] if t > self.text_va else 0
                    if prev in (0x4e800020, 0x4e800420) or prev >> 26 == 18 or prev == 0:
                        starts.add(t)
                        added += 1
            if not added:
                break
        ss = sorted(starts)
        return [(s, ss[i + 1] if i + 1 < len(ss) else self.text_end) for i, s in enumerate(ss)]

    # ---- embedded ELFs (SPU images) inside the main image
    def embedded_elfs(self):
        out = []
        for va, b, f in self.segs:
            k = b.find(b'\x7fELF', 1 if va == self.text_va else 0)
            while k >= 0:
                if b[k + 4] == 1 and b[k + 18:k + 20] == b'\x00\x17':   # ELF32, EM_SPU (23)
                    out.append(va + k)
                k = b.find(b'\x7fELF', k + 1)
        return out
