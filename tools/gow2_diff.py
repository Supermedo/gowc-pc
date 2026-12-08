"""SuperMedo GoW Collection decomp: instruction diff of a GOW1 function and a GOW2 function.

usage: gow2_diff.py <gow1 addr> <gow2 addr> [context]
Both are disassembled with tools/ppudis.py; addresses (>= 5 hex digits) and TOC slot offsets are masked, so the
diff shows what really differs (a "near" / "shape" pair in work/gow2/pairs.tsv). Annotations (call targets,
strings) are kept after ';' in the side listing of the changed lines.
"""
import difflib
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ppudis  # noqa: E402

LINE = re.compile(r'\s+([0-9a-f]{8}): [0-9a-f]{8}\s+(\S+)\s*([^;]*)(;.*)?')


_DIS = {}


def listing(game, addr):
    if game not in _DIS:
        _DIS[game] = ppudis.Dis(game)
    text = _DIS[game].run(addr, None)
    rows = []
    for l in text.split(chr(10)):
        m = LINE.match(l)
        if m:
            ops = re.sub(r'-?0x[0-9a-f]{5,}', 'A', m.group(3)).strip()
            ops = re.sub(r'(-?0x[0-9a-f]+)\(r2\)', 'TOC(r2)', ops)
            rows.append((m.group(2) + ' ' + ops, '%s %s %s %s' % (m.group(1), m.group(2), m.group(3).strip(), (m.group(4) or '').strip())))
    return rows


def main():
    a, b = int(sys.argv[1], 16), int(sys.argv[2], 16)
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 2
    x, y = listing('gow1', a), listing('gow2', b)
    print('gow1 %08x: %d instructions, gow2 %08x: %d instructions' % (a, len(x), b, len(y)))
    sm = difflib.SequenceMatcher(None, [r[0] for r in x], [r[0] for r in y], autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            continue
        print('--- %s gow1[%d:%d] gow2[%d:%d]' % (tag, i1, i2, j1, j2))
        for r in x[max(0, i1 - n):i1]:
            print('    ' + r[1])
        for r in x[i1:i2]:
            print('  - ' + r[1])
        for r in y[j1:j2]:
            print('  + ' + r[1])
        for r in x[i2:i2 + n]:
            print('    ' + r[1])


if __name__ == '__main__':
    main()
