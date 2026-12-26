"""Writes the numbers of tests into the documents that give them (run by "make generate", from the top of the repository).

The numbers are counted where the tests are: the suites in tests/run_suites.sh's list, the regex engine's patterns, sample lines
and results in tests/regex/, and the Windows test programs in tests/windows/. Each document's number is found by the words
around it; a sentence that is no longer there stops the script, so that a number can't go stale unnoticed. CI runs "make
generate" and fails if anything changes.
"""
import glob
import re
import sys

MAX_WIDTH = 131


def read(path):
    with open(path, encoding='utf-8') as file:
        return file.read()


def lines_in(path):
    return len(read(path).splitlines())


def counts():
    listed = re.search(r'^suites="([^"]*)"$', read('tests/run_suites.sh'), re.MULTILINE)
    if listed is None:
        sys.exit('gen_test_counts.py: no suites="..." line in tests/run_suites.sh')
    return {
        'suites': len(listed.group(1).split()),
        'patterns': lines_in('tests/regex/patterns.txt'),
        'samples': lines_in('tests/regex/samples.txt'),
        'results': lines_in('tests/regex/expected.out'),
        'windows_programs': len(glob.glob('tests/windows/*_test.c')),
    }


# (document, the number's name, a pattern whose first group is the number). Words may be wrapped onto the next line.
PLACES = [
    ('README.md', 'suites', r'(\d[\d,]*) test suites start Blite'),
    ('README.md', 'patterns', r'(\d[\d,]*) patterns, from the syntax files'),
    ('README.md', 'samples', r'search (\d[\d,]*)\s+sample\s+lines'),
    ('README.md', 'results', r'the (\d[\d,]*) lines of results'),
    ('README.md', 'windows_programs', r'run (\d[\d,]*) test programs'),
    ('CONTRIBUTING.md', 'suites', r'with (\d[\d,]*) test suites'),
    ('CONTRIBUTING.md', 'results', r'(\d[\d,]*) regex tests'),
    ('CLAUDE.md', 'results', r"against \.NET's results \((\d[\d,]*) lines\)"),
    ('tests/README.md', 'patterns', r'checks the regex engine: (\d[\d,]*) patterns'),
    ('tests/README.md', 'samples', r'on (\d[\d,]*) sample lines'),
]


def main():
    numbers = counts()
    documents = {}
    for path, name, pattern in PLACES:
        text = documents.get(path) or read(path)
        found = list(re.finditer(pattern, text))
        if len(found) != 1:
            sys.exit('gen_test_counts.py: %s holds "%s" %d times, not once' % (path, pattern, len(found)))
        number = found[0]
        documents[path] = text[:number.start(1)] + '{:,}'.format(numbers[name]) + text[number.end(1):]
    for path, text in documents.items():
        before = read(path).splitlines()
        for number, line in enumerate(text.splitlines(), 1):
            # A table's rows may be wider, as in `make style`.
            if line != before[number - 1] and len(line) > MAX_WIDTH and not line.startswith('|'):
                sys.exit('gen_test_counts.py: %s:%d is now wider than %d characters; wrap it' % (path, number, MAX_WIDTH))
        if text != read(path):
            with open(path, 'w', encoding='utf-8', newline='\n') as file:
                file.write(text)


main()
