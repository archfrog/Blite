"""
Checks F10 `run` and `cd` on Windows, where commands run with cmd.exe, in the Windows VM over SSH (vm_terminal.py;
CONTRIBUTING.md, "Testing on Windows in a virtual machine"): the output in a read-only buffer, the exit status, a command without
output, æøå in the output (cmd's own and a UTF-8 file's), `cd` showing and changing the folder commands run in, an open file
that a command changes being read again, and keys typed while a command runs being dropped. Run it on the Linux side, after
`make windows`:

    python3 tests/windows/vm_run.py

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


def text(e):
    """The buffer's lines on the screen, up to the first empty one."""
    lines = []
    for line in e.screen.display[1:-1]:
        if not line.strip():
            break
        lines.append(line.rstrip())
    return lines


def f10(e, command, shown):
    """Runs an F10 command and waits until the status line's message is shown; false if it never is."""
    e.send(K['f10'], command, '\r')
    try:
        e.wait_screen(lambda ed: message(ed) == shown, 'the message %r' % shown, 15)
        return True
    except AssertionError:
        return False


vm = VmTerminal()
vm.empty_folder('run')
vm.copy_in({'c.txt': 'gamma\r\n', 'sub/d.txt': 'delta\r\n', 'u.txt': 'æøå\r\n'}, 'run')

e = vm.ed(['c.txt'], cwd='run')
try:
    check(f10(e, 'cd', 'C:\\BliteTest\\run'), 'cd shows the folder Blite started in: %s' % message(e), e)

    ok = f10(e, 'run dir /b', 'Exit status 0.')
    check(ok and title(e) == '(run: dir /b)' and text(e) == ['c.txt', 'sub', 'u.txt'],
          'run dir /b puts the output in the buffer "(run: dir /b)", with the exit status', e)
    check(' RO ' in e.status(), 'which is read-only', e)

    check(f10(e, 'run exit /b 3', 'Exit status 3, and there is no output.'), 'a command without output gives its exit status', e)
    check(title(e) == '(run: dir /b)', 'and no new buffer', e)

    ok = f10(e, 'run type u.txt', 'Exit status 0.')
    check(ok and text(e) == ['æøå'], 'æøå from a UTF-8 file comes through: %s' % text(e), e)
    e.send(K['f10'], 'run echo ok', '\r')
    e.wait_screen(lambda ed: text(ed) == ['ok'], 'the output ok', 15)
    ok = f10(e, 'run echo æøå', 'Exit status 0.')
    check(ok and text(e) == ['æøå'], 'and from cmd\'s echo: %s' % text(e), e)

    check(f10(e, 'cd sub', 'C:\\BliteTest\\run\\sub'), 'cd sub changes the folder: %s' % message(e), e)
    ok = f10(e, 'run dir /b', 'Exit status 0.')
    check(ok and text(e) == ['d.txt'], 'and commands run there: %s' % text(e), e)
    check(f10(e, 'cd ..', 'C:\\BliteTest\\run'), 'cd .. goes back: %s' % message(e), e)

    e.send(alt('e'), 'c.txt', '\r')
    e.wait_screen(lambda ed: title(ed) == 'C:\\BliteTest\\run\\c.txt', 'c.txt shown')
    e.send(K['f10'], 'run echo changed> c.txt', '\r')
    e.wait_screen(lambda ed: title(ed) != 'C:\\BliteTest\\run\\c.txt' or 'Exit status' in ed.status(), 'the command run', 15)
    e.send(alt('e'), 'c.txt', '\r')
    try:
        e.wait_screen(lambda ed: text(ed) == ['changed'], 'c.txt read again', 10)
    except AssertionError:
        pass
    check(title(e) == 'C:\\BliteTest\\run\\c.txt' and text(e) == ['changed'], 'an open file the command changed is read again', e)

    # Keys typed while a command runs that it doesn't read are dropped when it ends (Mikael's choice), Ctrl+Z (zoom) too.
    e.send(K['f10'], 'run ping -n 3 127.0.0.1 > nul', '\r')
    e.wait_screen(lambda ed: 'ping' in ''.join(ed.screen.display), 'the command running', 15)
    e.send('xyz', '\x1a')
    try:  # before, the keys were typed into c.txt afterwards, over the exit status
        e.wait_screen(lambda ed: 'Exit status' in ed.status() or
                      (title(ed) == 'C:\\BliteTest\\run\\c.txt' and text(ed) != ['changed']), 'the command ended', 20)
    except AssertionError:
        pass
    check(title(e) == 'C:\\BliteTest\\run\\c.txt' and text(e) == ['changed'] and 'Only one window' not in e.status(),
          'keys typed while a command ran are dropped: %s %s' % (text(e), message(e)), e)
finally:
    e.close()
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
