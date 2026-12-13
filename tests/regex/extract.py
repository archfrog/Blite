"""Collects every pattern of the syntax files into patterns.txt for the regex test.

    python3 tests/regex/extract.py nano-syntax src/highlighting/builtin_syntaxes.nanorc

Each output line is "0" or "1" (1 = icolor, case-insensitive) followed by the
pattern as written in the file. Folders are read with their extra subfolder.
"""
import glob, os, re, sys

patterns = []

def quoted(s, i):
    # As in nano: a quoted pattern ends at a quote followed by a blank or the end of the line.
    j = i + 1
    while j < len(s):
        if s[j] == '"' and (j + 1 == len(s) or s[j + 1] in ' \t'):
            return s[i + 1:j], j + 1
        j += 1
    return None, len(s)

def scan(text):
    for line in text.splitlines():
        t = line.strip()
        m = re.match(r'(i?color|routine)\s+\S*\s*', t)
        if not m:
            continue
        ignore_case = t.startswith('icolor')
        if t.startswith('routine'):
            rest = t[len('routine'):].lstrip()
        else:
            rest = t[m.end():]
            if t.split()[1].startswith('"') or t.split()[1].startswith('start='):
                rest = t[len(t.split()[0]):].lstrip()
        i = 0
        while i < len(rest):
            if rest.startswith('start=', i) or rest.startswith('end=', i):
                i = rest.index('=', i) + 1
            if i < len(rest) and rest[i] == '"':
                pattern, i = quoted(rest, i)
                if pattern is not None:
                    patterns.append(('1' if ignore_case else '0') + pattern)
            else:
                i += 1

for source in sys.argv[1:]:
    if os.path.isdir(source):
        files = sorted(glob.glob(os.path.join(source, '*.nanorc')) + glob.glob(os.path.join(source, 'extra', '*.nanorc')))
    else:
        files = [source]
    for f in files:
        scan(open(f, encoding='utf-8', errors='replace').read())

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'patterns.txt')
open(out, 'w', encoding='utf-8').write('\n'.join(patterns) + '\n')
print(len(patterns), 'patterns written to', out)
