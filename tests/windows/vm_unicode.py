"""
Checks Unicode beyond Latin-1 typed into Blite on Windows, in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md, "Testing on
Windows in a virtual machine"): characters beyond U+FFFF (an emoji, a musical symbol), which Windows' pseudo-console (ConPTY)
delivers as two Alt+keypad entries of a UTF-16 surrogate half each, typed into the text and saved in UTF-8; and file names with
Japanese, Greek and an emoji, typed at Alt+E (as SSH passes command lines on lossily), shown in the title and saved under that
name. Run it on the Linux side, after `make windows`:

    python3 tests/windows/vm_unicode.py

Exits with 0 if every check passed.
"""
import base64
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_terminal import VmTerminal  # noqa: E402
from harness import alt, K  # noqa: E402

failures = 0
NAMES = ['日本語.txt', 'smile\U0001F600.txt', 'Ωmega ü.txt']


def check(ok, what, e=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if e is not None:
            print('\n'.join(line.rstrip() for line in e.screen.display if line.strip()))


def names_on_disk(vm):
    """The names of the files in the test folder, as Windows has them (through base64, as the output's encoding may blur them)."""
    script = ("Get-ChildItem -LiteralPath '%s' | ForEach-Object { "
              "[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($_.Name)) }" % vm.path('unicode'))
    return sorted(base64.b64decode(line).decode('utf-8') for line in vm.powershell(script).split())


vm = VmTerminal()
vm.empty_folder('unicode')
vm.copy_in({'typed.txt': ''}, 'unicode')

e = vm.ed(['typed.txt'], cwd='unicode')
try:
    e.type('a\U0001F600b\U0001D11Ec')
    check(e.line(1) == 'a\U0001F600b\U0001D11Ec', 'an emoji and U+1D11E typed arrive whole: %r' % e.line(1), e)
    e.send(alt('w'))
    e.wait_status('Write successful')
    saved = vm.read_file('unicode/typed.txt')
    check(saved == 'a\U0001F600b\U0001D11Ec\r\n'.encode('utf-8'), 'and are saved in UTF-8: %r' % saved, e)

    for name in NAMES:
        e.send(alt('e'))
        e.type(name)
        e.send(K['enter'])
        title = e.screen.display[0].strip(' ═')
        check(title == vm.path('unicode\\' + name), 'Alt+E %s: the title has the name: %s' % (name, title), e)
        e.type('x')
        e.send(alt('w'))
        e.wait_status('Write successful')
finally:
    e.close()
    vm.stop()

names = names_on_disk(vm)
check(names == sorted(NAMES + ['typed.txt']), 'the files have those names on disk: %s' % names)

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
