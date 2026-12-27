"""
Checks the keypad's +, - and * in a real Windows console window, in the Windows VM (vm_console.py; CONTRIBUTING.md, "Testing on
Windows in a virtual machine"): copy, cut and undo, with and without a marked block, and that the file saved holds what the
screen showed. The pseudo-console of SSH and Windows Terminal can't pass these keys on, so only a console window shows them
working. Run it on the Linux side, after `make windows windows-tests`:

    python3 tests/windows/vm_keypad.py

Exits with 0 if every check passed.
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


def text_rows(screen, count):
    """The first count rows of the text (the window's title is row 0, as the tests start Blite without borders)."""
    return screen.rows[1:1 + count]


vm = VmConsole()
try:
    screen = vm.start({'keypad.txt': 'one\r\ntwo\r\nthree\r\n'}, ['keypad.txt'])
    check(text_rows(screen, 3) == ['one', 'two', 'three'], 'Blite shows the file', screen)

    vm.keys('kp+')
    screen = vm.screen()
    check(screen.status.strip().startswith('Line copied to scrap.'), 'keypad + copies the line without a mark', screen)

    vm.keys('down', 'down', 'down', 'ins')
    screen = vm.screen()
    check(text_rows(screen, 5) == ['one', 'two', 'three', 'one', ''], 'Ins pastes it below the end', screen)

    vm.keys('up', 'up', 'up', 'kp-')
    screen = vm.screen()
    check(text_rows(screen, 4) == ['one', 'three', 'one', ''], 'keypad - cuts the line without a mark', screen)
    check(screen.status.strip().startswith('Line deleted to scrap.'), 'and says so', screen)

    vm.keys('kp*')
    screen = vm.screen()
    check(text_rows(screen, 5) == ['one', 'two', 'three', 'one', ''], 'keypad * undoes the cut', screen)

    vm.keys('ctrl+pgup', 'alt+l', 'down', 'kp+')
    screen = vm.screen()
    check(screen.status.strip().startswith('Block copied to scrap.'), 'keypad + copies a marked block', screen)

    vm.keys('ctrl+pgdn', 'down', 'ins')
    screen = vm.screen()
    check(text_rows(screen, 6) == ['one', 'two', 'three', 'one', 'one', 'two'], 'Ins pastes the block', screen)

    vm.keys('ctrl+pgup', 'alt+l', 'kp-')
    screen = vm.screen()
    check(text_rows(screen, 6) == ['two', 'three', 'one', 'one', 'two', ''], 'keypad - cuts a marked block', screen)

    vm.keys('alt+w')
    screen = vm.screen()
    saved = vm.read_file('keypad.txt')
    check(saved == b'two\r\nthree\r\none\r\none\r\ntwo\r\n', 'the saved file holds the same, with CRLF (%r)' % saved, screen)
finally:
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
