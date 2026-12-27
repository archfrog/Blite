"""
Checks files changed by other programs while Blite runs on Windows, where Blite learns of them from Windows' change notifications
(FileWatcher), in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md, "Testing on Windows in a virtual machine"): an
unmodified buffer is reloaded and undo brings its text back, a modified one only gets a message and is asked about before saving (n
saves it, y reloads it), the read-only attribute set and cleared, and a file deleted. The files are changed from a second SSH
connection. Run it on the Linux side, after `make windows`:

    python3 tests/windows/vm_reload.py

Exits with 0 if every check passed.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_terminal import VmTerminal  # noqa: E402
from harness import alt, ctrl  # noqa: E402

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


def wait_message(e, text, seconds=10):
    """Waits for a message holding `text`; returns the message, whatever it is then."""
    try:
        e.wait_status(text, seconds)
    except Exception:
        pass
    return message(e)


vm = VmTerminal()
vm.empty_folder('reload')
vm.copy_in({'a.txt': 'one\r\n', 'b.txt': 'bee\r\n'}, 'reload')
a_path = vm.path('reload/a.txt')

e = vm.ed(['a.txt', 'b.txt'], cwd='reload')
try:
    vm.copy_in({'a.txt': 'changed elsewhere\r\n'}, 'reload')
    shown = wait_message(e, 'reloaded')
    check(shown == 'a.txt has changed on disk and was reloaded.' and e.line(1) == 'changed elsewhere',
          'a file changed by another program is reloaded: %r' % shown, e)
    e.send(alt('u'))
    check(e.line(1) == 'one', 'and undo brings the text before back: %r' % e.line(1), e)
    e.send(ctrl('u'))
    check(e.line(1) == 'changed elsewhere' and not e.line(0).rstrip().endswith('*'),
          'redo makes it the file again, unmodified', e)

    e.send('home')
    e.type('mine ')
    vm.copy_in({'a.txt': 'changed again\r\n'}, 'reload')
    shown = wait_message(e, 'changed on disk')
    check(shown == 'a.txt changed on disk and in Blite.' and e.line(1) == 'mine changed elsewhere',
          'a modified buffer is not reloaded by itself, only told: %r' % shown, e)
    e.send(alt('w'))
    wait_message(e, 'Reload it')
    shown = e.status().strip()
    check(shown == 'a.txt changed on disk and in Blite.  Reload it [yn]?', 'saving asks first: %r' % shown, e)
    e.type('n')
    e.pump(0.5)
    saved = vm.read_file('reload/a.txt')
    check(saved == b'mine changed elsewhere\r\n', 'n keeps the buffer and saves it: %r' % saved, e)

    e.send('home')
    e.type('more ')
    vm.copy_in({'a.txt': 'theirs\r\n'}, 'reload')
    wait_message(e, 'changed on disk')
    e.send(alt('w'))
    wait_message(e, 'Reload it')
    e.type('y')
    wait_message(e, 'reloaded')
    shown = e.status().strip()
    check(shown.startswith('a.txt reloaded, not written.  Undo brings your own text back.  ') and e.line(1) == 'theirs'
          and vm.read_file('reload/a.txt') == b'theirs\r\n', 'y reloads it instead, and writes nothing: %r' % shown, e)
    e.send(alt('u'))
    check(e.line(1) == 'more mine changed elsewhere', 'undo brings the own text back: %r' % e.line(1), e)
    e.send(ctrl('u'))

    vm.ssh('attrib +r "%s"' % a_path)
    shown = wait_message(e, 'read-only')
    check(shown == 'a.txt is now read-only on disk.' and ' RO ' in e.status(), 'the read-only attribute set: %r' % shown, e)
    vm.ssh('attrib -r "%s"' % a_path)
    shown = wait_message(e, 'written again')
    check(shown == 'a.txt can be written again.' and ' RW ' in e.status(), 'and cleared: %r' % shown, e)

    e.send(alt('n'))
    vm.ssh('del "%s"' % vm.path('reload/b.txt'))
    shown = wait_message(e, 'no longer exists')
    check(shown == 'b.txt no longer exists on disk.' and e.line(1) == 'bee', 'a file deleted: %r, its text kept' % shown, e)
finally:
    e.close()
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
