"""
Checks that Blite refuses the names Windows keeps for devices (CON, PRN, AUX, NUL, COM0 to COM9, LPT0 to LPT9, CONIN$, CONOUT$,
also with an extension, as Windows 10 takes "aux.txt" for AUX) wherever a file name is given, in the Windows VM over SSH
(vm_terminal.py; CONTRIBUTING.md, "Testing on Windows in a virtual machine"): on the command line and at Alt+E (an error popup),
and at Alt+O, Write as, writing a block and Alt+R (the status line); names that only look like them (console.txt, com10.txt) are
files as any other. Run it on the Linux side, after `make windows`:

    python3 tests/windows/vm_devices.py

Exits with 0 if every check passed.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_terminal import VmTerminal  # noqa: E402
from harness import alt, K  # noqa: E402

failures = 0
# Names typed, and the device each one names, as the message names it: in capitals, as DOS did.
DEVICES = [('nul', 'NUL'), ('CON', 'CON'), ('aux.txt', 'AUX'), ('Com1', 'COM1'), ('lpt9.log', 'LPT9'), ('prn .c', 'PRN'),
           ('conin$', 'CONIN$'), ('sub\\nul.txt', 'NUL'), ('\\\\.\\nul', 'NUL')]
LOOK_ALIKES = ['console.txt', 'com10.txt', 'auxiliary.c', 'nullify.c']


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


def popup_text(e):
    """The text of the error popup, its lines joined; "" if none is open."""
    rows = [line.strip().strip('║').strip() for line in e.screen.display if line.strip().startswith('║')]
    return ' '.join(row for row in rows if row)


def answer(e, key, question, name):
    """Presses key, waits for the question, and answers with name."""
    e.send(key)
    e.wait_status(question)
    e.type(name)
    e.send(K['enter'])


vm = VmTerminal()
vm.empty_folder('devices')
vm.copy_in({'a.txt': 'alpha\r\n', 'sub/keep.txt': 'keep\r\n'}, 'devices')

e = vm.ed(['con'], cwd='devices')
try:
    shown = popup_text(e)
    check(shown == 'CON is a device in Windows, not a file.', 'on the command line: %r' % shown, e)
finally:
    e.close()

e = vm.ed(['a.txt'], cwd='devices')
try:
    for name, device in DEVICES:
        answer(e, alt('e'), 'File:', name)
        e.wait_screen(lambda e: popup_text(e) != '', 'the error popup')
        shown = popup_text(e)
        check(shown == '%s is a device in Windows, not a file.' % device, 'Alt+E %s: %r' % (name, shown), e)
        e.send(K['enter'])
        e.wait_screen(lambda e: popup_text(e) == '', 'the popup closed')
    for name in LOOK_ALIKES:
        answer(e, alt('e'), 'File:', name)
        check(e.screen.display[0].strip(' ═').endswith('\\' + name) and popup_text(e) == '',
              'Alt+E %s opens a new file' % name, e)
        e.type('x')
        e.send(alt('w'))
        e.wait_status('Write successful')

    e.send(alt('e'))
    e.wait_status('File:')
    e.type('a.txt')
    e.send(K['enter'])
    answer(e, alt('o'), 'output file name', 'prn')
    check(message(e) == 'PRN is a device in Windows, not a file.' and e.screen.display[0].strip(' ═').endswith('\\a.txt'),
          'Alt+O prn: %r, the name kept' % message(e), e)

    e.send(alt('l'))
    answer(e, alt('w'), 'Write marked area as:', 'nul')
    check(message(e) == 'NUL is a device in Windows, not a file.', 'writing a block to nul: %r' % message(e), e)
    e.send(K['esc'])

    answer(e, alt('r'), 'File to read:', 'aux')
    check(message(e) == 'AUX is a device in Windows, not a file.' and e.line(1) == 'alpha', 'Alt+R aux: %r' % message(e), e)
finally:
    e.close()

e = vm.ed([], cwd='devices')
try:
    e.type('x')
    answer(e, alt('w'), 'Write as:', 'com3.c')
    check(message(e) == 'COM3 is a device in Windows, not a file.', 'Write as com3.c, for a buffer without a file: %r'
          % message(e), e)
finally:
    e.close()
    vm.stop()

files = sorted(vm.powershell("Get-ChildItem -Recurse -File -Name -LiteralPath '%s'" % vm.path('devices')).split())
expected = sorted(['a.txt', 'sub\\keep.txt'] + LOOK_ALIKES)
check(files == expected, 'only the ordinary files are on disk: %s' % files)

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
