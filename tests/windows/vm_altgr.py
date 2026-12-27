"""
Checks typing with a non-US keyboard layout in a real Windows console window, in the Windows VM (vm_console.py; CONTRIBUTING.md,
"Testing on Windows in a virtual machine"): AltGr characters (Windows sends AltGr as Ctrl+Alt, which must not be taken for a
command), the same typed with Ctrl+Left Alt, the layout's own letters, dead keys, and the main keyboard's + - *, which must type
and not act as the keypad's copy, cut and undo. It needs the Danish layout in the VM (it checks first). Run it on the Linux side,
after `make windows windows-tests`:

    python3 tests/windows/vm_altgr.py

Exits with 0 if every check passed, 2 if the VM's layout isn't Danish.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_console import VmConsole  # noqa: E402

IN_WINDOWS_TERMINAL = os.environ.get('VM_TERMINAL') == 'wt'

failures = 0


def check(ok, what, screen=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if screen is not None:
            print(screen)


def typed_row(vm, keys, expected, what):
    """Presses keys on a new last line and checks that the line shows expected."""
    vm.keys('ctrl+pgdn', 'end', 'enter', *keys)
    screen = vm.screen()
    row = screen.cursor[0]
    check(screen.rows[row] == expected, '%s: %s' % (what, expected), screen)


vm = VmConsole()
try:
    vm.start({'altgr.txt': 'start\r\n'}, ['altgr.txt'])

    vm.keys('end', 'semicolon')
    screen = vm.screen()
    if screen.rows[1] != 'startæ':
        print('The VM\'s keyboard layout is not Danish (the key right of L typed %r, not "æ")' % screen.rows[1][5:])
        sys.exit(2)
    vm.keys('backspace')

    typed_row(vm, ['altgr+2', 'altgr+3', 'altgr+4', 'altgr+5', 'altgr+7', 'altgr+8', 'altgr+9', 'altgr+0', 'altgr+equal',
                   'altgr+102nd', 'altgr+e', 'altgr+m'], '@£$€{[]}|\\€µ', 'AltGr characters')
    # Windows Terminal keeps Ctrl+Alt+1 to 9 for itself (switch to a tab; its default settings), so they never reach Blite there.
    ctrl_alt = '€\\' if IN_WINDOWS_TERMINAL else '@{€\\'
    typed_row(vm, ['ctrl+alt+2', 'ctrl+alt+7', 'ctrl+alt+e', 'ctrl+alt+102nd', 'ctrl+alt+a'], ctrl_alt,
              'Ctrl+Left Alt types the AltGr characters, as AltGr (and Ctrl+Alt+A, which has none, nothing)')
    typed_row(vm, ['semicolon', 'apostrophe', 'leftbrace', 'shift+semicolon', 'shift+apostrophe', 'shift+leftbrace'],
              'æøåÆØÅ', 'the layout\'s letters')
    typed_row(vm, ['equal', 'e', 'shift+equal', 'a', 'rightbrace', 'u', 'shift+rightbrace', 'o', 'altgr+rightbrace', 'n',
                   'equal', 'space'], 'éàüôñ´', 'dead keys')
    typed_row(vm, ['minus', 'slash', 'shift+backslash', 'shift+0', 'shift+7'], '+-*=/', 'the main keyboard\'s + - * = /')

    vm.keys('alt+w')
    screen = vm.screen()
    check(screen.status.strip().startswith('Write successful.'), 'saved', screen)
    saved = vm.read_file('altgr.txt')
    expected = ('start\r\n@£$€{[]}|\\€µ\r\n' + ctrl_alt + '\r\næøåÆØÅ\r\néàüôñ´\r\n+-*=/\r\n').encode('utf-8')
    check(saved == expected, 'the saved file holds the same, in UTF-8 with CRLF (%r)' % saved, screen)
finally:
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
