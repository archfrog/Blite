"""
Checks Windows paths in Blite, in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md, "Testing on Windows in a virtual
machine"): \\ and / between folders and names in any case naming one buffer, completion and .. at Alt+E, wildcards, absolute
paths with a drive, a folder whose name has spaces and æøå (typed, as SSH passes command lines on lossily), a file whose
read-only attribute is set, and short names (NTFS's 8.3 names, LONG_F~1, as File Explorer hands over a deep file): the title has
the long ones, and the file is one buffer by either name. Run it on the Linux side, after `make windows`:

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


def full_path(row):
    """The path of a buffer list row, which shows the number, the name (after a "*" if modified) and then the folder."""
    parts = row.strip(' ║').split()
    return parts[-1].rstrip('\\') + '\\' + parts[1].lstrip('*')


def buffer_names(e):
    """The paths of the buffers the buffer list shows (closed again)."""
    e.send(alt('b'))
    rows = [line for line in e.screen.display if ') ' in line and '║' in line]
    e.send(K['esc'])
    return [full_path(row) for row in rows]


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

# WINDOWS-SLASHES: / alone works everywhere. Completion adds the separator typed last (\ when none was), also after ~ and ..,
# and in the list's folders and ../; Alt+R, Alt+W and Alt+O take names with /; what Blite shows keeps \.
def answer(e):
    return e.status().strip()


e = vm.ed([], cwd='paths')
try:
    e.send(alt('e'), 'su', K['tab'])
    check(answer(e) == 'File: sub\\', 'nothing typed: Tab adds \\: %s' % answer(e), e)
    e.send(K['esc'])
    e.wait_screen(lambda ed: 'File:' not in ed.status(), 'the question closed')
    e.send(alt('e'), './su', K['tab'])
    check(answer(e) == 'File: ./sub/', './su and Tab give ./sub/: %s' % answer(e), e)
    e.send('b', K['tab'])
    check(answer(e) == 'File: ./sub/bravo.txt', 'and then the name: %s' % answer(e), e)
    e.send(K['esc'])
    e.wait_screen(lambda ed: 'File:' not in ed.status(), 'the question closed')
    e.send(alt('e'), 'C:/BliteTest/path', K['tab'])
    check(answer(e) == 'File: C:/BliteTest/paths/', 'C:/BliteTest/path gives C:/BliteTest/paths/: %s' % answer(e), e)
    e.send(K['esc'])
    e.wait_screen(lambda ed: 'File:' not in ed.status(), 'the question closed')
    e.send(alt('e'), 'C:\\BliteTest/path', K['tab'])
    check(answer(e) == 'File: C:\\BliteTest/paths/', 'mixed: the last one typed: %s' % answer(e), e)
    e.send(K['esc'])
    e.wait_screen(lambda ed: 'File:' not in ed.status(), 'the question closed')
    e.send(alt('e'), 'sub/..', K['tab'])
    check(answer(e) == 'File: sub/../', 'sub/.. gives sub/../: %s' % answer(e), e)
    e.send(K['esc'])
    e.wait_screen(lambda ed: 'File:' not in ed.status(), 'the question closed')
    e.send(alt('e'), 'wild/', K['tab'])
    rows = [line.strip(' ║') for line in e.screen.display if '║' in line]
    check(rows[:1] == ['../'], 'the list of wild/ starts with ../: %s' % rows[:3], e)
    e.send(K['esc'], K['esc'])
    e.wait_screen(lambda ed: 'File:' not in ed.status(), 'the question closed')

    e.send(alt('e'), 'sub/a.txt', '\r')
    check(title(e) == 'C:\\BliteTest\\paths\\sub\\a.txt', 'sub/a.txt opens, shown with \\: %s' % title(e), e)
    e.send(alt('r'), '../sub/bravo.txt', '\r')
    check([e.line(i).rstrip() for i in (1, 2)] == ['beta', 'alpha'], 'Alt+R reads ../sub/bravo.txt', e)
    e.send(alt('l'), alt('w'), '../sub/block.txt', '\r')
    e.wait_status('Write successful.')
    check(vm.read_file('paths/sub/block.txt') == b'beta\r\n', 'Alt+W writes a block to ../sub/block.txt', e)
    e.send(alt('o'))
    e.send(*([K['bksp']] * 40))
    e.send('../sub/renamed.txt', '\r')
    check(title(e).rstrip('*') == 'C:\\BliteTest\\paths\\sub\\renamed.txt', 'Alt+O takes ../sub/renamed.txt: %s' % title(e), e)
finally:
    e.close()
    vm.stop()

# Short names: the VM's C: has them (C:\BLITET~1 for C:\BliteTest); cmd's %~sI gives a file's.
vm.copy_in({'long_folder_name/some_long_file.txt': 'short\r\n'}, 'paths')
long_file = vm.path('paths/long_folder_name/some_long_file.txt')
short_file = vm.ssh('for %%I in (%s) do @echo %%~sI' % long_file).strip()
short_folder = short_file.rsplit('\\', 1)[0]
print('      %s' % short_file)
e = vm.ed([short_file], cwd='paths')
try:
    check('~' in short_file and title(e) == long_file, 'a file given by its short name has its long one in the title: %s' % title(e), e)
    e.send(alt('e'), long_file, '\r')
    check(buffer_names(e) == [long_file], 'and is the same buffer by its long name: %s' % buffer_names(e), e)
    e.send(alt('e'), short_folder + '\\new.txt', '\r')
    new_file = vm.path('paths/long_folder_name/new.txt')
    check(title(e) == new_file, 'a new file in a folder given by its short name gets the folder\'s long one: %s' % title(e), e)
finally:
    e.close()
    vm.stop()

# The buffer list shows a file's folder after its name: C:\ for one in the root folder, with its separator (never written).
e = vm.ed(['C:\\blite-test-never-written.txt'], cwd='paths')
try:
    e.send(alt('b'))
    rows = [line.strip(' ║') for line in e.screen.display if ') ' in line and '║' in line]
    e.send(K['esc'])
    check(rows == ['1)  blite-test-never-written.txt  C:\\'], 'a file in C:\\ has the folder C:\\ in the buffer list: %s' % rows, e)
finally:
    e.close()
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
