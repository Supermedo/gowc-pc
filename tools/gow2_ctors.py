"""SuperMedo GoW Collection decomp: relink GOW2 static initializers that are decompiled now.

usage: gow2_ctors.py [--apply]
src/gow2/boot/static_init.cpp calls a placeholder fn_XXXXXXXX for every .ctors entry not decompiled yet. When a
GOW2 function X is tagged `@gow2 X` elsewhere (shared GOW1 C++ after gow2_tag.py, or src/gow2 code), the call is
replaced by the C++ function under that tag (qualified with its namespace) and the placeholder declaration by a
forward declaration. Functions in an anonymous namespace or declared static are reported, not relinked.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SI = os.path.join(ROOT, 'src', 'gow2', 'boot', 'static_init.cpp')
TAG = re.compile(r'@gow2(?:-inline)?\s+([0-9a-fA-F]{8})')
FUNC = re.compile(r'^(static\s+)?[\w:<>,\s\*&]*?\b([A-Za-z_]\w*)\s*\(\s*\)')


CODE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|' + r"'(?:\\.|[^'\\])*'", re.S)
TOKS = re.compile(r'namespace\s*([\w:]*)\s*\{|\{|\}')


def namespaces_at(src):
    """the namespaces open at the end of src ('' = anonymous), by brace matching outside comments/strings"""
    stack = []
    for m in TOKS.finditer(CODE.sub(' ', src)):
        t = m.group(0)
        if t == '}':
            if stack:
                stack.pop()
        else:
            stack.append(m.group(1) if t.startswith('namespace') else None)
    return [x for x in stack if x is not None]


def find_defs(want):
    out = {}
    for d, _, fs in os.walk(os.path.join(ROOT, 'src')):
        if os.path.basename(d) == 'gen':
            continue
        for f in fs:
            p = os.path.join(d, f)
            if not f.endswith('.cpp') or os.path.samefile(p, SI):
                continue
            text = open(p, encoding='utf-8', errors='replace').read()
            if '@gow2' not in text:
                continue
            lines = text.split('\n')
            pos = 0
            for i, l in enumerate(lines):
                hits = [a.lower() for a in TAG.findall(l) if a.lower() in want and '-inline' not in l.split(a)[0][-9:]]
                if hits and '//' in l and not l.split('//')[0].strip():
                    for j in range(i + 1, min(i + 4, len(lines))):
                        s = lines[j].strip()
                        if not s or s.startswith('//'):
                            continue
                        m = FUNC.match(s)
                        if m:
                            before = text[:pos]
                            stack = namespaces_at(before)
                            anon = '' in stack
                            ns = '::'.join(x for x in stack if x)
                            for a in hits:
                                out.setdefault(a, (ns, m.group(2), bool(m.group(1)) or anon, os.path.relpath(p, ROOT)))
                        break
                pos += len(l) + 1
    return out


def main():
    text = open(SI, encoding='utf-8').read()
    calls = re.findall(r'^    fn_([0-9a-f]{8})\(\);', text, re.M)
    defs = find_defs(set(calls))
    n = 0
    for a in calls:
        if a not in defs:
            continue
        ns, fn, hidden, path = defs[a]
        if hidden:
            print('not relinked (static / anonymous namespace): %s %s::%s in %s' % (a, ns, fn, path))
            continue
        q = '::' + ns + '::' + fn if ns else '::' + fn
        print('relink %s -> %s (%s)' % (a, q, path))
        text = re.sub(r'^    fn_%s\(\);   // (.*?)( \(open\))?$' % a,
                      lambda m: '    %s();   // @gow2 %s; %s' % (q, a, m.group(1)), text, flags=re.M)
        text = text.replace('void fn_%s();\n' % a, '')
        decl = 'namespace %s { void %s(); }\n' % (ns, fn) if ns else 'void %s();\n' % fn
        if decl not in text:
            k = text.index('\n// not decompiled yet (GOW2)')
            text = text[:k].rstrip('\n') + '\n' + decl + text[k:]
        n += 1
    # the other way: a relinked entry whose GOW2 address is no longer tagged (closed) anywhere else
    linked = re.findall(r'^    ::[\w:]+\(\);   // @gow2(?:-open)? ([0-9a-f]{8});', text, re.M)
    still = find_defs(set(linked))
    for a in linked:
        if a in still and not re.search(r'^    ::[\w:]+\(\);   // @gow2-open %s;' % a, text, re.M):
            continue
        print('unlink %s (not tagged @gow2 outside static_init.cpp now)' % a)
        text = re.sub(r'^    ::[\w:]+\(\);   // @gow2(?:-open)? %s; (.*)$' % a,
                      lambda m: '    fn_%s();   // %s (open)' % (a, m.group(1)), text, flags=re.M)
        decl = 'void fn_%s();\n' % a
        if decl not in text:
            k = text.index('// not decompiled yet (GOW2)\nextern "C" {\n') + len('// not decompiled yet (GOW2)\nextern "C" {\n')
            text = text[:k] + decl + text[k:]
        n += 1
    if '--apply' in sys.argv and n:
        open(SI, 'w', encoding='utf-8', newline='\n').write(text)
    print('%d initializers %s' % (n, 'relinked' if '--apply' in sys.argv else 'to relink (dry run)'))


if __name__ == '__main__':
    main()
