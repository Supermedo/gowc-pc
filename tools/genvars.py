"""SuperMedo GoW Collection decomp: draft C++ for a function that only adds VFS tweak variables and
frame registrations (Ghidra C in work/<game>/ghidra_c). Prints the body and the globals it needs; lines it
cannot translate are kept as '// ??' comments for hand work.

usage: genvars.py gow1 ADDR [dir-param-name]"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

TOC = 0x502968
ADD = {'001c3a44': 'add_f32', '001c326c': 'add_s32', '001c3924': 'add_u32', '001c314c': 'add_s16',
       '001c3d00': 'add_u16', '001c2f74': 'add_s8', '001c3060': 'add_u8', '001c3484': 'add_flag'}
game, addr = sys.argv[1], sys.argv[2].lower().replace('0x', '').zfill(8)
e = Elf(os.path.join(ROOT, 'work/bin/GOW1.elf'))
src = open(os.path.join(ROOT, 'work', game, 'ghidra_c', addr + '.c')).read()
body = src[src.index('{', src.index('fn_' + addr)) + 1: src.rindex('}')]
toc = lambda k: e.u32(TOC - 4 * int(k, 16))
bases, globs, ext = {}, {}, set()


def cstr(a):
    try:
        s = e.cstr(a)
        return s if s and s.isprintable() else None
    except Exception:
        return None


def arg(a):
    a = a.strip()
    m = re.fullmatch(r'"(.*)"', a)
    if m:
        return '"%s"' % m.group(1)
    m = re.fullmatch(r'(?:\(\w+ \*\))?ppuVar\d\[-0x([0-9a-f]+)\]', a)
    if m:
        v = toc(m.group(1))
        s = cstr(v)
        if s:
            return '"%s"' % s
        globs['%08x' % v] = 1
        return 'g_%08x' % v
    m = re.fullmatch(r'\*\(undefined4 \*\)ppuVar\d\[-0x([0-9a-f]+)\]', a)
    if m:
        return 'DEREF(g_%08x)' % toc(m.group(1))
    m = re.fullmatch(r'&(?:DAT|PTR_\w+?)_([0-9a-f]{8})', a)
    if m:
        globs[m.group(1)] = 1
        return 'g_%s' % m.group(1)
    m = re.fullmatch(r'(\w+) \+ (0x[0-9a-f]+|\d+)', a)
    if m and m.group(1) in bases:
        return '%s + %s' % (bases[m.group(1)], m.group(2))
    if a in bases:
        return bases[a]
    if re.fullmatch(r'param_\d', a):
        return a
    if re.fullmatch(r'0x[0-9a-f]+|\d+', a):
        return a
    return None


out = []
handler = None
skip = False
lines = [l.strip() for l in body.splitlines()]
i = -1
while i + 1 < len(lines):
    i += 1
    s = lines[i]
    if skip:
        if re.fullmatch(r'\*\(uint \*\)\(\w+ \+ 0x14\) = .*\| uVar\d+;', s):
            skip = False
            if i + 1 < len(lines) and lines[i + 1] == '}':
                i += 1
            out.append('    vfs::set_handler(v, %s);' % (handler or 'HANDLER'))
        continue
    if re.fullmatch(r'bVar\d+ = \*pbVar\d+;', s):
        skip = True
        continue
    if not s or re.match(r'(undefined|ulonglong|longlong|uint|int|bool|byte|double|float)\b[^=(]*;$', s) or 'ppuVar' in s and '&PTR_PTR' in s:
        continue
    if s == 'return;':
        continue
    m = re.fullmatch(r'(\w+)\[(0x[0-9a-f]+|\d+)\] = (0|0x[0-9a-f]+);', s)
    if m and m.group(1) in bases:
        out.append('    %s[%s] = %s;   // the Ghidra element type: check' % (bases[m.group(1)], m.group(2), m.group(3)))
        continue
    m = re.fullmatch(r'(\w+) = ppuVar\d\[-0x([0-9a-f]+)\];', s)
    if m and m.group(1).startswith('puVar') and 0x4d0000 <= toc(m.group(2)) < 0x500000:
        try:
            handler = 'fn_%08x' % e.u32(toc(m.group(2)))
            ext.add(handler[3:])
            continue
        except Exception:
            pass
    m = re.fullmatch(r'(\w+) = ZEXT48\(ppuVar\d\[-0x([0-9a-f]+)\]\);', s) or re.fullmatch(r'(\w+) = \(\w+ \*?\)ppuVar\d\[-0x([0-9a-f]+)\];', s) or re.fullmatch(r'(\w+) = ppuVar\d\[-0x([0-9a-f]+)\];', s)
    if m:
        v = toc(m.group(2))
        if cstr(v):
            bases[m.group(1)] = '"%s"' % cstr(v)
            continue
        globs['%08x' % v] = 1
        bases[m.group(1)] = 'g_%08x' % v
        continue
    m = re.fullmatch(r'(?:\w+ = )?fn_([0-9a-f]{8})\((.*)\);', s)
    if m:
        f, args = m.group(1), [x for x in re.split(r',(?![^(]*\))', m.group(2)) if x.strip()]
        conv = [arg(x) for x in args]
        pre = '    v = ' if re.match(r'\w+ = fn_', s) else '    '
        if f in ADD and len(conv) == 3 and None not in conv:
            out.append('%svfs::%s(%s, %s, %s);' % (pre, ADD[f], conv[0], conv[1], conv[2]))
            continue
        if f == '001c401c' and len(conv) == 4 and None not in conv:
            out.append('%svfs::add_string(%s, %s, reinterpret_cast<char*>(%s), %s);' % (pre, conv[0], conv[1], conv[2], conv[3]))
            continue
        if f == '001c2594':
            out.append('    vfs::end_group(%s);' % (conv[0] if conv and conv[0] else 'dir'))
            continue
        if f == '001c4644' and conv and conv[0]:
            out.append('    vfs::make_dir(%s);' % conv[0]); continue
        if f == '001c4610' and conv and conv[0]:
            out.append('    vfs::make_group(%s);' % conv[0]); continue
        if None not in conv:
            ext.add(f)
            out.append('    fn_%s(%s);' % (f, ', '.join(conv)))
            continue
    out.append('    // ?? ' + s)
size = {g: 4 for g in globs}
for l in out:
    for g, off in re.findall(r'g_([0-9a-f]{8}) \+ (0x[0-9a-f]+|\d+)', l):
        size[g] = max(size.get(g, 4), int(off, 0) + 4)
print('extern "C" {')
for g in sorted(size):
    print('extern gowc::u8 g_%s[0x%x];' % (g, max(size[g], 4)))
for f in sorted(ext):
    print('void fn_%s();' % f)
print('}')
print('\n'.join(out))
