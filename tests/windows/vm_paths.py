"""
Checks Windows paths in Blite, in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md, "Testing on Windows in a virtual
machine"): \\ and / between folders and names in any case naming one buffer, completion and .. at Alt+E, wildcards, absolute
paths with a drive, a folder whose name has spaces and æøå (typed, as SSH passes command lines on lossily), and a file whose
read-only attribute is set. Run it on the Linux side, after `make windows`:

    python3 tests/windows/vm_paths.py

Exits with 0 if every check passed.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_terminal import VmTerminal  # noqa: E402
from harness import alt, K  # noqa: E402

failures = 0


def check(ok, what, e=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if e is not None:
            print('\n'.join(line.rstrip() for line in e.screen.display if line.strip()))


def message(e):
    """The message on the status line, without the fields."""
    return re.split(r'\s{2,}', e.status().strip())[0]


def title(e):
    return e.screen.display[0].strip(' ═')


def buffer_names(e):
    """The paths the buffer list shows (closed again)."""
    e.send(alt('b'))
    rows = [line for line in e.screen.display if ') ' in line and '║' in line]
    e.send(K['esc'])
    return [row.strip(' ║').split()[-1] for row in rows]


vm = VmTerminal()
vm.empty_folder('paths')
vm.copy_in({'sub/a.txt': 'alpha\r\n', 'sub/bravo.txt': 'beta\r\n', 'c.txt': 'gamma\r\n', 'ro.txt': 'locked\r\n',
            'wild/1.txt': '1\r\n', 'wild/2.txt': '2\r\n', 'wild/3.log': '3\r\n'}, 'paths')
vm.make_folder('paths/mappe med æøå')
vm.ssh('attrib +r %s' % vm.path('paths/ro.txt'))

e = vm.ed(['sub\\a.txt', 'sub/a.txt', 'SUB\\A.TXT'], cwd='paths')
try:
    check(title(e) == 'C:\\BliteTest\\paths\\sub\\a.txt', 'the title has the full Windows path: %s' % title(e), e)
    names = buffer_names(e)
    check(names == ['C:\\BliteTest\\paths\\sub\\a.txt'], 'sub\\a.txt, sub/a.txt and SUB\\A.TXT are one buffer: %s' % names, e)

    e.send(alt('e'), 'b', K['tab'])
    check(e.status().strip() == 'File: bravo.txt', 'Alt+E completes a name in the buffer\'s folder: %s' % e.status().strip(), e)
    e.send(K['esc'])
    e.wait_screen(lambda ed: 'File:' not in ed.status(), 'the question closed')

    e.send(alt('e'), '..\\c', K['tab'])
    check(e.status().strip() == 'File: ..\\c.txt', 'and after ..\\: %s' % e.status().strip(), e)
    e.send('\r')
    check(title(e) == 'C:\\BliteTest\\paths\\c.txt', 'Enter opens it: %s' % title(e), e)

    e.send(alt('e'), 'wild\\*.txt', '\r')
    check(message(e) == '2 files opened.', 'wild\\*.txt opens the two .txt files: %s' % message(e), e)

    e.send(alt('e'), 'C:\\BliteTest\\paths\\sub\\bravo.txt', '\r')
    check(title(e) == 'C:\\BliteTest\\paths\\sub\\bravo.txt', 'an absolute path with a drive opens: %s' % title(e), e)
    e.send(alt('e'), 'C:/BliteTest/paths/c.txt', '\r')
    check(title(e) == 'C:\\BliteTest\\paths\\c.txt', 'and one with / shows the buffer already open: %s' % title(e), e)
    check(len(buffer_names(e)) == 5, 'with no new buffer: %s' % buffer_names(e), e)

    e.send(alt('e'), 'mappe med æøå\\ny.txt', '\r')
    check(title(e) == 'C:\\BliteTest\\paths\\mappe med æøå\\ny.txt', 'a new file in a folder with æøå: %s' % title(e), e)
    e.send('hej', alt('w'))
    e.wait_status('Write successful.')
    saved = vm.read_file('paths/mappe med æøå/ny.txt')
    check(saved == b'hej\r\n', 'is saved there, with CRLF as Windows\' default: %r' % saved, e)

    e.send(alt('e'), '..\\ro.txt', '\r')
    check(title(e) == 'C:\\BliteTest\\paths\\ro.txt' and ' RO ' in e.status(), 'a file with the read-only attribute is RO', e)
    e.send('x')
    check(e.screen.display[1].rstrip() == 'locked', 'and typing doesn\'t change it', e)
finally:
    e.close()
    vm.stop()
    vm.ssh('attrib -r %s' % vm.path('paths/ro.txt'))

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
