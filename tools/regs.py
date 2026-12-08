"""SuperMedo GoW Collection decomp: list the frame_register (0x1b6db0) calls of a function: name and the
native function its OPD value points to (or the data word, when the value is loaded through one).

usage: regs.py gow1 0xADDR"""
import re
import subprocess
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

game, addr = sys.argv[1], int(sys.argv[2], 16)
e = Elf(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'work/bin/GOW1.elf'))
out = subprocess.run([sys.executable, os.path.join(os.path.dirname(__file__), 'ppudis.py'), game, hex(addr), '4000'],
                     capture_output=True, text=True).stdout
regs = {}
for line in out.splitlines():
    m = re.search(r'(\w+)\s+(r\d+), (-?0x[0-9a-f]+|\d+)\((r\d+)\)\s*;\s*\[([0-9a-f]+)\] = ([0-9a-f]+)', line)
    if m and m.group(1) == 'lwz' and m.group(4) == 'r2':
        regs[m.group(2)] = ('toc', int(m.group(6), 16))
        continue
    m = re.search(r'lwz\s+(r\d+), 0\((r\d+)\)', line)
    if m and m.group(2) in regs and regs[m.group(2)][0] == 'toc':
        regs[m.group(1)] = ('deref', e.u32(regs[m.group(2)][1]))
        continue
    m = re.search(r'mr\s+(r\d+), (r\d+)', line)
    if m and m.group(2) in regs:
        regs[m.group(1)] = regs[m.group(2)]
        continue
    if 'bl ' in line and '0x1b6db0' in line:
        n, v = regs.get('r4'), regs.get('r5')
        try:
            name = e.cstr(n[1])
        except Exception:
            name = '?'
        val = v[1] if v else 0
        try:
            fn = e.u32(val)
        except Exception:
            fn = 0
        print('%-32s value %08x -> fn_%08x %s' % (name, val, fn, '(via data word)' if v and v[0] == 'deref' else ''))
    if line.strip().endswith('blr'):
        break
