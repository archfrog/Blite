"""
Checks that Blite's scrap and the Windows clipboard are one, in a real console window in the Windows VM (vm_console.py;
CONTRIBUTING.md, "Testing on Windows in a virtual machine"), as the clipboard belongs to the desktop, which a session over SSH has
none of: Ins pastes text another program put on the clipboard (beyond ASCII and U+FFFF too), copying and cutting put it there for
other programs, and with --no-clipboard neither happens. The other program is PowerShell's Set-Clipboard and Get-Clipboard, run
with F10 run from small .cmd files, as the Danish layout has no keys in type() for a PowerShell line. The VM has no SPICE agent, so
its clipboard never reaches the host's. Last, the console's own Paste types the text, as keys. Run it on the Linux side, after
`make windows windows-tests`:

    python3 tests/windows/vm_clipboard.py

Exits with 0 if every check passed.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_console import VmConsole  # noqa: E402

failures = 0

FOREIGN = 'Grüße æøå € \U0001F600\r\nzwei'
SET_CLIPBOARD = '@powershell -NoProfile -Command "Get-Content -Encoding UTF8 -Raw clipin.txt | Set-Clipboard"\r\n'
GET_CLIPBOARD = ('@powershell -NoProfile -Command "Get-Clipboard -Raw | Set-Content -Encoding UTF8 -NoNewline clipout.txt"\r\n')
HELPERS = {'clipin.txt': FOREIGN, 'setclip.cmd': SET_CLIPBOARD, 'getclip.cmd': GET_CLIPBOARD}


def check(ok, what, screen=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if screen is not None:
            print(screen)


def run(vm, command, back_to):
    """F10 run COMMAND, then back to the buffer whose title holds back_to (Alt+N, as run shows its output's buffer)."""
    vm.keys('f10')
    vm.type('run ' + command)
    vm.keys('enter')
    vm.wait_screen(lambda s: '(run: ' in s.rows[0], 30)
    vm.keys('alt+n')
    return vm.wait_screen(lambda s: back_to in s.rows[0], 30)


def clipboard(vm):
    """The clipboard's text, as another program (Get-Clipboard) reads it."""
    run(vm, 'getclip.cmd', vm.current_file)
    text = vm.read_file('clipout.txt').decode('utf-8')
    return text[1:] if text.startswith('\ufeff') else text


vm = VmConsole()
try:
    vm.current_file = 'clip.txt'
    vm.start(dict(HELPERS, **{'clip.txt': 'first\r\nsecond\r\n'}), ['clip.txt'])
    if not vm.layout_is_danish():
        raise RuntimeError('the VM\'s keyboard layout is not Danish, which type() needs')
    run(vm, 'setclip.cmd', 'clip.txt')
    vm.keys('ins')
    screen = vm.screen()
    check(screen.rows[1].startswith('Grüße æøå € ') and screen.rows[2] == 'zweifirst',
          'Ins pastes what another program put on the clipboard', screen)
    vm.keys('alt+w')
    vm.screen()
    saved = vm.read_file('clip.txt')
    expected = ('Grüße æøå € \U0001F600\r\nzweifirst\r\nsecond\r\n').encode('utf-8')
    check(saved == expected, 'all of it, the emoji too (%r)' % saved)

    vm.keys('ctrl+pgup', 'alt+l', 'kp+')
    vm.screen()
    text = clipboard(vm)
    check(text == 'Grüße æøå € \U0001F600\r\n', 'a line copied in Blite is on the clipboard for other programs: %r' % text)

    vm.keys('ctrl+pgup', 'down', 'down', 'alt+l', 'kp-')
    screen = vm.screen()
    text = clipboard(vm)
    check(text == 'second\r\n' and screen.rows[3] == '', 'and a line cut: %r' % text, screen)

    vm.current_file = 'plain.txt'
    vm.start(dict(HELPERS, **{'plain.txt': 'own\r\n'}), ['plain.txt'],
             options='--no-borders --no-restore --autosave off --no-clipboard')
    run(vm, 'setclip.cmd', 'plain.txt')
    vm.keys('alt+l', 'kp+')
    vm.screen()
    text = clipboard(vm)
    check(text == FOREIGN, 'with --no-clipboard, copying leaves the clipboard alone: %r' % text)
    vm.keys('ins')
    screen = vm.screen()
    check(screen.rows[1:3] == ['own', 'own'], 'and Ins pastes Blite\'s own scrap, not the clipboard', screen)

    # The console's own Paste types the clipboard's text as keys, an emoji as two Alt+keypad entries of a surrogate half each.
    vm.keys('ctrl+pgdn', 'end', 'alt+space', 'e', 'p')
    vm.screen()
    vm.keys('alt+w')
    vm.screen()
    saved = vm.read_file('plain.txt').decode('utf-8')
    check(saved == 'own\r\nown' + FOREIGN + '\r\n', 'the console\'s Paste types it whole, the emoji too: %r' % saved)
finally:
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
