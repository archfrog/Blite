"""
Checks BRIEF's Alt keys with a non-US keyboard layout in a real Windows console window, in the Windows VM (vm_console.py;
CONTRIBUTING.md, "Testing on Windows in a virtual machine"): Alt+Minus is the key that types `-` (on the Danish layout where US
has `/`), not the one in US Minus's place, Alt+digits drop bookmarks, Shift doesn't change an Alt letter, and Alt with the
layout's own letters (æ, ø, å) types nothing. It needs the Danish layout in the VM (it checks first). Run it on the Linux side,
after `make windows windows-tests`:

    python3 tests/windows/vm_alt_keys.py

Exits with 0 if every check passed, 2 if the VM's layout isn't Danish.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_console import VmConsole  # noqa: E402

failures = 0


def check(ok, what, screen=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if screen is not None:
            print(screen)


def title(screen):
    return screen.rows[0].strip(' ═')


def message(screen):
    return screen.status.strip().split('  ')[0]


FILES = {'a.txt': 'one\r\ntwo\r\nthree\r\n', 'b.txt': 'bbb\r\n'}
vm = VmConsole()
try:
    vm.start(FILES, ['a.txt'])
    if not vm.layout_is_danish():
        print('The VM\'s keyboard layout is not Danish')
        sys.exit(2)

    screen = vm.start(FILES, ['a.txt', 'b.txt'])  # anew, as the check typed into a.txt
    vm.keys('alt+slash')
    screen = vm.screen()
    check(title(screen).endswith('b.txt'), 'Alt+- (the key that types -) shows the previous buffer: %s' % title(screen), screen)
    vm.keys('alt+n')
    screen = vm.screen()
    check(title(screen).endswith('a.txt'), 'Alt+N the next: %s' % title(screen), screen)
    vm.keys('alt+minus')
    screen = vm.screen()
    check(title(screen) == 'C:\\BliteTest\\a.txt' and screen.rows[1] == 'one',
          'Alt on the key in US Minus\'s place (+ on the Danish layout) does nothing', screen)

    vm.keys('alt+1')
    screen = vm.screen()
    check(message(screen) == 'Bookmark dropped.', 'Alt+1 drops a bookmark: %r' % message(screen), screen)
    vm.keys('down', 'down', 'alt+0', 'up')
    vm.keys('alt+j')
    vm.type('1')
    vm.keys('enter')
    screen = vm.screen()
    check(screen.cursor == (1, 0), 'Alt+J 1 jumps back to it: cursor %s' % (screen.cursor,), screen)
    vm.keys('alt+j')
    vm.type('10')
    vm.keys('enter')
    screen = vm.screen()
    check(screen.cursor == (3, 0), 'Alt+0 drops bookmark 10, and Alt+J 10 finds it: cursor %s' % (screen.cursor,), screen)

    vm.keys('alt+shift+l')
    screen = vm.screen()
    check(message(screen) == 'Line mark set.', 'Alt+Shift+L is Alt+L: %r' % message(screen), screen)
    vm.keys('alt+l')

    vm.keys('alt+semicolon', 'alt+apostrophe', 'alt+leftbrace')
    screen = vm.screen()
    check(title(screen) == 'C:\\BliteTest\\a.txt' and screen.rows[1:4] == ['one', 'two', 'three'],
          'Alt+æ, Alt+ø and Alt+å type nothing', screen)
finally:
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
