"""
Checks Blite on a Windows network share, in a real console window in the Windows VM (vm_console.py; CONTRIBUTING.md, "Testing on
Windows in a virtual machine"): a file opened and saved through \\\\win11\\BliteShare, Alt+E's list in a folder of the share and at
its top (where there is nothing above to go to), F10 `cd` to a share's folder and `run` refused there (cmd.exe can't run in one),
and a share that doesn't exist. It needs the share (CONTRIBUTING.md tells how Mikael made it) and the Danish layout (it checks
first). It runs in the console window, not over SSH: a login with an SSH key has no password to reach a share with, not even one
on the same machine. Run it on the Linux side, after `make windows windows-tests`:

    python3 tests/windows/vm_share.py

Exits with 0 if every check passed, 2 if the share or the layout is missing.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_console import VmConsole  # noqa: E402

SHARE = '\\\\win11\\BliteShare'
failures = 0


def check(ok, what, screen=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if screen is not None:
            print(screen)


def message(screen):
    return re.split(r'\s{2,}', screen.status.strip())[0]


def title(screen):
    return screen.rows[0].strip(' ═')


def popup_rows(screen):
    """The rows inside a popup's frame, without the frame."""
    return [row.strip().strip('║').strip() for row in screen.rows if row.strip().startswith('║')]


vm = VmConsole()
vm.empty_folder('share')
vm.copy_in({'a.txt': 'alpha\r\n', 'sub/b.txt': 'beta\r\n'}, 'share')
try:
    screen = vm.start({}, [SHARE + '\\share\\a.txt'])
    if title(screen) != SHARE + '\\share\\a.txt' or 'alpha' not in screen.rows[1]:
        print('Blite could not open %s\\share\\a.txt: is the share there (net share BliteShare)?' % SHARE)
        print(screen)
        sys.exit(2)
    if not vm.layout_is_danish():
        print('The VM\'s keyboard layout is not Danish')
        sys.exit(2)
    check(True, 'a file opens through the share: %s' % title(screen))

    vm.keys('x', 'alt+w')
    screen = vm.screen()
    check(message(screen) == 'Write successful.' and vm.read_file('share/a.txt') == b'xalpha\r\n',
          'and is saved there: %r' % vm.read_file('share/a.txt'), screen)

    vm.keys('alt+e', 'tab')
    screen = vm.screen()
    check(popup_rows(screen) == ['..\\', 'a.txt', 'sub\\'], 'Alt+E and Tab list the share\'s folder: %s' % popup_rows(screen),
          screen)
    vm.keys('esc', 'esc')
    vm.screen()

    vm.keys('alt+e')
    vm.type(SHARE + '\\')
    vm.keys('tab')
    screen = vm.screen()
    rows = popup_rows(screen)
    check(rows != [] and '..\\' not in rows, 'at the share\'s top the list has nothing above it: %s' % rows[:3], screen)
    # The test folder has more names than the popup has rows: typing filters the list.
    vm.type('share')
    screen = vm.screen()
    rows = popup_rows(screen)
    check('share\\' in rows, 'and holds the shared folder: %s' % rows[:3], screen)
    vm.keys('esc', 'esc')
    vm.screen()

    vm.keys('f10')
    vm.type('cd ' + SHARE + '\\share')
    vm.keys('enter')
    screen = vm.screen()
    check(message(screen) == SHARE + '\\share', 'F10 cd goes to a folder of the share: %s' % message(screen), screen)
    vm.keys('f10')
    vm.type('run dir')
    vm.keys('enter')
    screen = vm.screen()
    check(message(screen) == 'Run: cmd.exe cannot run commands in a network folder (\\\\server\\share).',
          'and F10 run says cmd.exe can\'t run there: %s' % message(screen), screen)

    vm.keys('alt+e')
    vm.type('//win11/BliteShare/share/su')
    vm.keys('tab')
    screen = vm.screen()
    check(screen.status.strip() == 'File: //win11/BliteShare/share/sub/', 'a share with / completes with /: %s' % screen.status.strip(),
          screen)
    vm.type('b.txt')
    vm.keys('enter')
    screen = vm.screen()
    check(title(screen) == SHARE + '\\share\\sub\\b.txt', 'and opens, shown with \\: %s' % title(screen), screen)

    vm.keys('alt+e')
    vm.type('\\\\nosuch\\x\\a.txt')
    vm.keys('enter')
    screen = vm.wait_screen(lambda s: not s.status.strip().startswith('File:'))
    text = ' '.join(' '.join(popup_rows(screen)).split())
    frame = next((row for row in screen.rows if '╔' in row), '')
    check('Error' in frame, 'a share that doesn\'t exist gives the error popup', screen)
    check("\\\\nosuch\\x\\a.txt can't be opened: the folder \\\\nosuch\\x doesn't exist." in text, 'saying so: %s' % text, screen)
finally:
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
