"""SuperMedo GoW Collection decomp: harvest names of decompiled functions/globals from src/ tags.

A tag comment "// @gow1 0016d174" (several allowed on one line, also @gow2 / @gow2-open) names the function defined
right after it, or the global declared on the same line. Writes work/<game>/names_src.tsv, which
ghidra_fix.py and ppudis.py load after names.tsv. scan() / scan_file() are used by other tools
(gow2_pair.py, gow2_files.py).
"""
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TAG = re.compile(r'@(gow1|gow2|gamesel)(?:-open)?\s+([0-9a-fA-F]{8})')   # @gow2-open: same code as the GOW1 function
FUNC = re.compile(r'^[\w:<>,\s\*&]*?\b([A-Za-z_]\w*)\s*\(')
GLOBAL = re.compile(r'^\s*[\w:<>,\s\*&]+?\b([A-Za-z_]\w*)(\[[^\]]*\])?\s*(=[^;]*)?;')


def namespace_of(text, pos):
    ns = re.findall(r'namespace\s+([\w:]+)\s*\{', text[:pos])
    return ns[-1] if ns else ''


def scan_file(path, out=None):
    """{game: {address: name}} from one file's tags (added to out when given)"""
    out = out if out is not None else {'gow1': {}, 'gow2': {}, 'gamesel': {}}
    text = open(path, encoding='utf-8', errors='replace').read()
    lines = text.split('\n')
    offs = [0]
    for l in lines:
        offs.append(offs[-1] + len(l) + 1)
    for i, l in enumerate(lines):
        tags = TAG.findall(l)
        if not tags:
            continue
        name = None
        code = l.split('//')[0]
        m = GLOBAL.match(code) if code.strip() else None
        if m:
            name = m.group(1)
        else:   # function on the next non-comment line
            for j in range(i + 1, min(i + 6, len(lines))):
                s = lines[j].strip()
                if not s or s.startswith('//'):
                    continue
                m = FUNC.match(s)
                if m and m.group(1) not in ('if', 'for', 'while', 'switch', 'return'):
                    name = m.group(1)
                break
        if not name:
            continue
        ns = namespace_of(text, offs[i]).replace('gowc::', '').replace('gowc', '')
        full = (ns.replace('::', '_') + '_' if ns else '') + name
        for g, a in tags:
            out[g].setdefault(int(a, 16), full)
    return out


def scan(root_dirs=None, exclude=()):
    """{game: {address: name}} from the tags under src/ (or under the given directories), minus files ending in
    one of exclude"""
    out = {'gow1': {}, 'gow2': {}, 'gamesel': {}}
    for top in (root_dirs or [os.path.join(ROOT, 'src')]):
        for d, _, files in os.walk(top):
            for f in files:
                p = os.path.join(d, f)
                if f.endswith(('.cpp', '.h')) and not p.replace(os.sep, '/').endswith(tuple(exclude)):
                    scan_file(p, out)
    return out


def main():
    out = scan()
    os.makedirs(os.path.join(ROOT, 'work', 'gamesel'), exist_ok=True)
    for g, names in out.items():
        p = os.path.join(ROOT, 'work', g, 'names_src.tsv')
        with open(p, 'w', encoding='utf-8') as fp:
            for a in sorted(names):
                fp.write('%08x %s\n' % (a, names[a]))
        print(g, len(names), 'names')


if __name__ == '__main__':
    main()
