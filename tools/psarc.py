"""SuperMedo GoW Collection decomp: read PSARC archives (gow1.psarc / gow2.psarc), read-only.

usage: psarc.py <archive> list [pattern]          list files (size, compressed size) matching a glob pattern
       psarc.py <archive> extract <pattern> <dir>  extract matching files below <dir>
       psarc.py gow1 ...                           shortcut for the GOW1 archive on the user's dump

The archive is only opened for reading. Format: big-endian header 'PSAR', version, 'zlib', toc length,
entry size (30), entry count, block size, flags; entries {md5[16], first block u32, size u40, offset u40};
then a table of compressed block sizes (u16 for 64 KB blocks, 0 = a full uncompressed block). Entry 0 is
the manifest: the file names, newline separated, in entry order.
"""
import fnmatch
import os
import struct
import sys
import zlib

DUMP = r'<your game copy>\PS3_GAME\USRDIR'
SHORT = {'gow1': os.path.join(DUMP, 'GOW1', 'exec', 'gow1.psarc'),
         'gow2': os.path.join(DUMP, 'GOW2', 'exec', 'gow2.psarc')}


class Psarc:
    def __init__(self, path):
        self.fp = open(path, 'rb')
        h = self.fp.read(32)
        magic, ver, comp, toc_len, ent_size, count, block, flags = struct.unpack('>4sI4sIIIII', h)
        if magic != b'PSAR' or comp != b'zlib':
            raise ValueError('not a zlib PSARC: %r %r' % (magic, comp))
        self.block = block
        toc = self.fp.read(toc_len - 32)
        self.entries = []
        for i in range(count):
            e = toc[i * ent_size:(i + 1) * ent_size]
            first = struct.unpack_from('>I', e, 16)[0]
            size = int.from_bytes(e[20:25], 'big')
            off = int.from_bytes(e[25:30], 'big')
            self.entries.append((first, size, off))
        bsz = 2 if block <= 0x10000 else (3 if block <= 0x1000000 else 4)
        tab = toc[count * ent_size:]
        self.blocks = [int.from_bytes(tab[k:k + bsz], 'big') for k in range(0, len(tab) - bsz + 1, bsz)]
        names = self.read(0).decode('utf-8', 'replace').split('\n')
        self.names = [''] + [n for n in names if n != '' or False][:count - 1]

    def read(self, i):
        first, size, off = self.entries[i]
        out = bytearray()
        b = first
        self.fp.seek(off)
        while len(out) < size:
            n = self.blocks[b]
            want = n if n else self.block
            raw = self.fp.read(want)
            if n and raw[:1] == b'\x78':
                try:
                    raw = zlib.decompress(raw)
                except zlib.error:
                    pass
            out += raw[:min(len(raw), size - len(out))]
            b += 1
        return bytes(out)

    def compressed_size(self, i):
        first, size, off = self.entries[i]
        nblk = (size + self.block - 1) // self.block
        return sum(self.blocks[first + k] or self.block for k in range(nblk))


def main():
    arc = SHORT.get(sys.argv[1], sys.argv[1])
    p = Psarc(arc)
    cmd = sys.argv[2]
    pat = sys.argv[3] if len(sys.argv) > 3 else '*'
    hits = [i for i in range(1, len(p.entries)) if fnmatch.fnmatch(p.names[i].lower(), pat.lower())]
    if cmd == 'list':
        for i in hits:
            print('%10d %10d  %s' % (p.entries[i][1], p.compressed_size(i), p.names[i]))
        print('%d of %d files' % (len(hits), len(p.entries) - 1))
    elif cmd == 'extract':
        dst = sys.argv[4]
        for i in hits:
            out = os.path.join(dst, p.names[i].lstrip('/\\'))
            os.makedirs(os.path.dirname(out), exist_ok=True)
            with open(out, 'wb') as f:
                f.write(p.read(i))
        print('extracted %d files to %s' % (len(hits), dst))


if __name__ == '__main__':
    main()
