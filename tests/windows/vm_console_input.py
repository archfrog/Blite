"""
Checks Windows' console input in a real console window, in the Windows VM (vm_console.py; CONTRIBUTING.md, "Testing on Windows in
a virtual machine"): a paste, which the console delivers as key presses that Blite must tell from typing (paste_batch_text), so
that auto-indent doesn't indent pasted lines a second time; and a window made larger and smaller again, which Blite must draw
anew. Blite copies the text to paste itself, with keypad +, so that its sharing of the scrap with Windows' clipboard is checked
too. Pasting and sizing use the window's system menu (Alt+Space), whose letters are those of an English Windows. Run it on the
Linux side, after `make windows windows-tests`:

    python3 tests/windows/vm_console_input.py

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


SOURCE = 'int main(void)\r\n{\r\n\tif (x)\r\n\t\ty = 1;\r\n}\r\n'

vm = VmConsole()
try:
    screen = vm.start({'paste.c': SOURCE}, ['paste.c'])
    size = (screen.columns, screen.height)

    # The lines "\tif (x)" and "\t\ty = 1;" to the clipboard, then pasted at the start of the line below "}".
    vm.keys('down', 'down', 'alt+l', 'down', 'kp+')
    screen = vm.screen()
    check(screen.status.strip().startswith('Block copied to scrap.'), 'keypad + copies the block', screen)
    vm.keys('ctrl+pgdn', 'down', 'home', 'alt+space', 'e', 'p')
    screen = vm.screen()
    pasted = screen.rows[6:9] == ['        if (x)', '                y = 1;', '']
    check(pasted, 'the console\'s Paste puts the lines in once indented', screen)
    vm.keys('alt+w')
    vm.screen()
    saved = vm.read_file('paste.c')
    expected = (SOURCE + '\tif (x)\r\n\t\ty = 1;\r\n').encode('ascii')
    check(saved == expected, 'the saved file has the pasted lines as they were copied (%r)' % saved)

    vm.keys('alt+space', 'x')
    screen = vm.screen()
    larger = (screen.columns, screen.height)
    check(larger[0] > size[0] and larger[1] > size[1], 'Maximize makes the window larger: %s to %s' % (size, larger), screen)
    drawn = 'Line: ' in screen.status and screen.rows[0].strip().startswith('═')
    check(drawn, 'and Blite draws it anew, status line at the bottom', screen)
    vm.keys('alt+space', 'r')
    screen = vm.screen()
    check((screen.columns, screen.height) == size, 'Restore gives the first size back: %s' % (size,), screen)
    check('Line: ' in screen.status and screen.rows[1] == 'int main(void)', 'and Blite draws it anew', screen)
finally:
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
