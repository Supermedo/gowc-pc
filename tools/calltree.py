"""SuperMedo GoW Collection decomp: what a function needs before it can run natively.

usage: calltree.py gow1 <addr> [depth]   -> callee tree (not yet decompiled ones marked '*'), plus totals
       calltree.py gow1 <addr> --flat    -> every not-yet-decompiled function reachable, by address
Edges come from Ghidra's call graph (work/<game>/ghidra_c/index.tsv) plus our own bl scan (refs.tsv);
calls through pointers (vtables, callbacks) are not followed.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import progress  # noqa: E402


def load(game):
    calls, size, name = {}, {}, {}
    for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        size[int(r[0], 16)] = int(r[2])
        name[int(r[0], 16)] = r[4]
    for l in open(os.path.join(ROOT, 'work', game, 'refs.tsv'), encoding='utf-8').readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        calls.setdefault(int(r[0], 16), set()).update(int(x, 16) for x in r[1].split(',') if x)
    idx = os.path.join(ROOT, 'work', game, 'ghidra_c', 'index.tsv')
    for l in open(idx, encoding='utf-8').readlines()[1:]:
        r = l.rstrip('\n').split('\t')
        if len(r) > 3:
            calls.setdefault(int(r[0], 16), set()).update(int(x, 16) for x in r[3].split(',') if x)
    for nm in ('names.tsv', 'names_src.tsv'):
        p = os.path.join(ROOT, 'work', game, nm)
        if os.path.exists(p):
            for l in open(p, encoding='utf-8'):
                l = l.split('#')[0].strip()
                if l:
                    a, n = l.split()[:2]
                    name[int(a, 16)] = n
    return calls, size, name


def main():
    game, root = sys.argv[1], int(sys.argv[2], 16)
    calls, size, name = load(game)
    done = progress.tags()[game]
    flat = '--flat' in sys.argv
    depth = int(sys.argv[3]) if len(sys.argv) > 3 and not flat else 3
    seen = set()
    todo = [root]
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        todo.extend(calls.get(f, ()))
    left = sorted(f for f in seen if f not in done and size.get(f) and not name.get(f, '').startswith(('sys', 'cell', 'sce', '_sys')))
    if flat:
        for f in left:
            print('%08x %6d %s' % (f, size[f], name.get(f, '')))
    else:
        shown = set()

        def walk(f, d):
            mark = ' ' if f in done else '*'
            print('%s%s%08x %s (%d)' % ('  ' * d, mark, f, name.get(f, ''), size.get(f, 0)))
            if d >= depth or f in shown:
                return
            shown.add(f)
            for c in sorted(calls.get(f, ())):
                walk(c, d + 1)
        walk(root, 0)
    print('reachable %d functions (%d bytes); not decompiled %d (%d bytes)' % (
        len(seen), sum(size.get(f, 0) for f in seen), len(left), sum(size[f] for f in left)))


if __name__ == '__main__':
    main()
