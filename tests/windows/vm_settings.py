"""
Checks Blite's configuration files on Windows, in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md, "Testing on Windows in
a virtual machine"): the global blite.cfg under %USERPROFILE%\\.config\\blite (its settings and its [startup] files, named with ~
and /), the project file .blite.cfg found from a subfolder, its session written with / and relative to the project folder (only
the files inside it) and restored at the next start, and CRLF for a new file. USERPROFILE points at a folder of the test's own, so
the test account's own settings are never read or written. Run it on the Linux side, after `make windows`:

    python3 tests/windows/vm_settings.py

Exits with 0 if every check passed.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_terminal import VmTerminal  # noqa: E402
from harness import alt, K  # noqa: E402

failures = 0

GLOBAL = '[settings]\r\ntab_width = 3\r\n\r\n[startup]\r\nopen = "~/notes/global.md"\r\n'
OPTIONS = '--no-borders --autosave off'


def check(ok, what, e=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if e is not None:
            print('\n'.join(line.rstrip() for line in e.screen.display if line.strip()))


def full_path(row):
    """The path of a buffer list row, which shows the number, the name (after a "*" if modified) and then the folder."""
    parts = row.strip(' ║').split()
    return parts[-1].rstrip('\\') + '\\' + parts[1].lstrip('*')


def buffer_names(e):
    """The paths of the buffers the buffer list shows (closed again)."""
    e.send(alt('b'))
    rows = [line for line in e.screen.display if ') ' in line and '║' in line]
    e.send(K['esc'])
    return sorted(full_path(row) for row in rows)


def leave(e):
    """Alt+X, answering a question about modified buffers with y, and waits for Blite to end."""
    e.send(alt('x'))
    e.pump(1.0)
    if '[ynw]' in e.status() or '[yn]' in e.status():
        e.send('y')
        e.pump(1.0)
    e.close()


vm = VmTerminal()
vm.empty_folder('settings')
vm.copy_in({'home/.config/blite/blite.cfg': GLOBAL, 'home/notes/global.md': '# Notes\r\n',
            'project/.blite.cfg': '# The project.\r\n', 'project/README.md': '# Read me\r\n',
            'project/src/main.c': 'int main(void)\r\n{\r\n}\r\n'}, 'settings')
home = vm.path('settings/home')
project = vm.path('settings/project')
environment = {'USERPROFILE': home}

e = vm.ed(['main.c', '..\\README.md'], cwd='settings/project/src', options=OPTIONS, environment=environment)
try:
    names = buffer_names(e)
    expected = sorted(['~\\notes\\global.md', project + '\\README.md', project + '\\src\\main.c'])
    check(names == expected, 'the files named, and the global [startup] file with ~ and /: %s' % names, e)
    check(e.screen.display[0].strip(' ═') == project + '\\src\\main.c', 'the first file named is shown', e)

    e.send(K['down'])
    e.send(K['tab'])
    check('Char: 4' in e.status(), 'tab_width = 3 from the global file under %%USERPROFILE%%: %s' % e.status().strip(), e)
    e.send(K['bksp'])

    e.send(alt('e'))
    e.type('new.txt')
    e.send(K['enter'])
    e.type('fresh')
    e.send(alt('w'))
    e.wait_status('Write successful')
    saved = vm.read_file('settings/project/src/new.txt')
    check(saved == b'fresh\r\n', 'a new file gets CRLF: %r' % saved, e)
finally:
    leave(e)

cfg = vm.read_file('settings/project/.blite.cfg').decode('utf-8')
paths = re.findall(r'^path = (.*)$', cfg, re.MULTILINE)
check(cfg.startswith('# The project.\n'), 'the project file keeps its comment: %r' % cfg[:40])
check(sorted(paths) == ['"README.md"', '"src/main.c"', '"src/new.txt"'],
      'the session has the project\'s files, with / and relative to it, not the global one: %s' % paths)
check('\r' not in cfg, 'and is written with LF only')

e = vm.ed([], cwd='settings/project', options=OPTIONS, environment=environment)
try:
    names = buffer_names(e)
    expected = sorted(['~\\notes\\global.md', project + '\\README.md', project + '\\src\\main.c', project + '\\src\\new.txt'])
    check(names == expected, 'the next start restores them: %s' % names, e)
finally:
    leave(e)
vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
