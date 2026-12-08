"""SuperMedo GoW Collection decomp: replace fn_XXXXXXXX placeholders whose target got decompiled.

For each `relink:` reported by gen_stubs.py, finds the tagged definition (`// @gow1 XXXXXXXX` followed by a
function definition), its namespace and a header declaring it, then in each caller file: drops the
placeholder declaration, renames the calls and adds the #include. Argument types may still need a manual
fix (placeholders often used void*); the build tells.

usage: relink.py gow1 [--dry]
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEF = re.compile(r'^[\w:<>,\s\*&]*?\b([A-Za-z_]\w*)\s*\((?:[^;]*$|.*\)\s*(?:const\s*)?\{.*)')


def find_def(game, addr):
    tag = re.compile(r'@%s(?:-inline)?\s+%s\b' % (game, addr), re.I)
    for root, _, files in os.walk(os.path.join(ROOT, 'src')):
        if os.sep + 'gen' in root:
            continue
        for f in files:
            if not f.endswith('.cpp'):
                continue
            p = os.path.join(root, f)
            lines = open(p, encoding='utf-8', errors='ignore').read().split('\n')
            for i, l in enumerate(lines):
                if tag.search(l):
                    for j in range(i + 1, min(i + 8, len(lines))):
                        s = lines[j]
                        if s.startswith('//') or not s.strip() or s.strip().startswith('//'):
                            continue
                        m = DEF.match(s)
                        if m and m.group(1) not in ('if', 'for', 'while', 'switch', 'return'):
                            return p, lines, j, m.group(1)
                        break
    return None


def namespace_at(lines, j):
    stack = []
    for l in lines[:j]:
        m = re.match(r'^namespace\s*([\w:]*)\s*\{', l)
        if m and '}' not in l:   # one-line namespaces open and close
            stack.append(m.group(1))
        elif re.match(r'^\}\s*//\s*namespace', l) and stack:
            stack.pop()
    return '::'.join(x for x in stack if x)


def main():
    game = sys.argv[1]
    dry = '--dry' in sys.argv
    out = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'gen_stubs.py'), game],
                         capture_output=True, text=True, cwd=ROOT).stdout
    todo = []
    for l in out.split('\n'):
        m = re.match(r'relink: fn_([0-9a-f]{8}) is decompiled; update (.*)', l)
        if m:
            files = sorted(set(x.strip().rsplit(':', 1)[0] for x in m.group(2).split(',')))
            todo.append((m.group(1), files))
    fails = []
    for addr, files in todo:
        d = find_def(game, addr)
        if not d:
            fails.append(addr)
            continue
        path, lines, j, name = d
        ns = namespace_at(lines, j)
        qual = (ns + '::' if ns else '') + name
        hdr = os.path.splitext(path)[0] + '.h'
        inc = os.path.relpath(hdr, os.path.join(ROOT, 'src')).replace('\\', '/') if os.path.exists(hdr) else None
        if inc and not re.search(r'\b%s\s*\(' % name, open(hdr, encoding='utf-8', errors='ignore').read()):
            inc = None
        for f in files:
            fp = os.path.join(ROOT, f)
            s = open(fp, encoding='utf-8').read()
            def redecl(m):   # no header: keep a declaration, in the definition's namespace
                if inc:
                    return ''
                d = re.sub(r'extern\s+"C"\s*', '', m.group(0)).replace('fn_' + addr, name).strip()
                d = d.split('//')[0].strip()   # a trailing comment would swallow the closing brace
                return ('namespace %s { %s }\n' % (ns, d)) if ns else d + '\n'
            # a declaration starts in column 0 (calls inside functions are indented)
            s2 = re.sub(r'^(?:extern "C" )?[A-Za-z][^\n={]*\bfn_%s\s*\([^\n{]*\);[^\n]*\n' % addr, redecl, s,
                        flags=re.M)
            s2 = re.sub(r'\bfn_%s\b' % addr, qual if not qual.startswith('gowc::') else '::' + qual, s2)
            if inc and ('#include "%s"' % inc) not in s2 and os.path.abspath(fp) != os.path.abspath(path):
                s2 = re.sub(r'(#include "[^"]+"\n)', r'\1#include "%s"\n' % inc, s2, count=1)
            print('%s -> %s in %s%s' % (addr, qual, f, '' if inc else ' (no header found)'))
            if not dry:
                open(fp, 'w', encoding='utf-8', newline='\n').write(s2)
    if fails:
        print('no definition found: ' + ' '.join(fails))


if __name__ == '__main__':
    main()
