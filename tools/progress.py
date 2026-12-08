"""SuperMedo GoW Collection decomp: progress report.

Scans src/ for address tags "// @gow1 XXXXXXXX" / "@gow2 XXXXXXXX" (decompiled) and "@lib gow1 XXXXXXXX"
(SDK library functions replaced by a PC implementation) and compares with work/<game>/functions.tsv. One line
may carry tags of both games (`// @gow1 001f3a20 @gow2 00148c10`: GOW1 code that is also GOW2 code).
"@gow2-open Y" / "@lib gow2-open Y" (tools/gow2_tag.py) mark GOW2 functions whose code equals the tagged GOW1
function but whose callees differ: shown apart, not counted as done.
usage: progress.py [gow1|gow2|gamesel] [--missing gow1 N]   (list the N largest functions not done yet)
"@gamesel X" / "@lib gamesel X": GAMESEL.self, the PS3 game-select menu (work/gamesel/functions.tsv).
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TAG = re.compile(r'@(gow1|gow2|gamesel)(?:-inline)?\s+([0-9a-fA-F]{8})')
LIB = re.compile(r'@lib\s+(gow1|gow2|gamesel)\s+([0-9a-fA-F]{8})')
OPEN = re.compile(r'@(?:lib\s+)?(gow2)-open\s+([0-9a-fA-F]{8})')


def load(game):
    rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'work', game, 'functions.tsv')).readlines()[1:]]
    return {int(r[0], 16): (int(r[2]), r[3]) for r in rows}


class Quarantine:
    """work/quarantine.txt: files not integrated yet (left out of the build and the stubs).
    'dir/' covers a folder, '!file' keeps one file in."""

    def __init__(self):
        self.dirs, self.files, self.keep = [], set(), set()
        try:
            lines = open(os.path.join(ROOT, 'work', 'quarantine.txt'), encoding='utf-8').read().splitlines()
        except OSError:
            lines = []
        for l in (x.strip() for x in lines):
            if not l or l.startswith('#'):
                continue
            keep = l.startswith('!')
            path = os.path.normcase(os.path.normpath(os.path.join(ROOT, l.lstrip('!'))))
            if keep:
                self.keep.add(path)
            elif l.endswith('/'):
                self.dirs.append(path + os.sep)
            else:
                self.files.add(path)

    def __contains__(self, p):
        p = os.path.normcase(os.path.normpath(p))
        if p in self.keep:
            return False
        return p in self.files or any(p.startswith(d) for d in self.dirs)


def quarantined():
    return Quarantine()


def tags(lib=False, skip=(), rx=None):
    done = {'gow1': set(), 'gow2': set(), 'gamesel': set()}
    for d, _, files in os.walk(os.path.join(ROOT, 'src')):
        for f in files:
            if os.path.normcase(os.path.join(d, f)) in skip:
                continue
            if f.endswith(('.cpp', '.h', '.inc')):
                text = open(os.path.join(d, f), encoding='utf-8', errors='replace').read()
                for m in (rx or (LIB if lib else TAG)).finditer(text):
                    done[m.group(1)].add(int(m.group(2), 16))
    return done


def main():
    done, lib, opn = tags(), tags(True), tags(rx=OPEN)
    games = [g for g in ('gow1', 'gow2', 'gamesel') if g in sys.argv[1:2]] or ['gow1', 'gow2', 'gamesel']
    for game in games:
        fs = load(game)
        code = {a: v for a, v in fs.items() if v[1] != 'import'}
        tot = sum(v[0] for v in code.values())
        d = [a for a in code if a in done[game]]
        dsz = sum(code[a][0] for a in d)
        r = [a for a in code if a in lib[game] and a not in done[game]]
        rsz = sum(code[a][0] for a in r)
        print('%s: %5d / %5d functions  %6.2f%% of code decompiled (%d / %d bytes); SDK replaced: %d functions, %.2f%%' % (
            game, len(d), len(code), 100.0 * dsz / tot, dsz, tot, len(r), 100.0 * rsz / tot))
        o = [a for a in code if a in opn[game] and a not in done[game] and a not in lib[game]]
        if o:
            osz = sum(code[a][0] for a in o)
            print('%s: shared with GOW1 but a callee differs (@gow2-open): %d functions, %.2f%% (%d bytes)' % (
                game, len(o), 100.0 * osz / tot, osz))
    if '--missing' in sys.argv:
        k = sys.argv.index('--missing')
        game, n = sys.argv[k + 1], int(sys.argv[k + 2])
        fs = load(game)
        todo = sorted(((v[0], a) for a, v in fs.items()
                       if v[1] != 'import' and a not in done[game] and a not in lib[game]), reverse=True)
        for sz, a in todo[:n]:
            print('  %08x %6d' % (a, sz))


if __name__ == '__main__':
    main()
