"""
Checks that Blite leaves the console's code page as it found it, in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md,
"Testing on Windows in a virtual machine"): Blite switches the console's output to UTF-8 while it runs, and must put back what was
set before, Windows' default (437 in the VM), UTF-8 (chcp 65001, which many use and Blite must work with) or another (850),
after `blite --version` and after an editing session ended with Alt+X. vm_tests.py runs every other test with 65001 too. Run it on
the Linux side, after `make windows`:

    python3 tests/windows/vm_code_page.py

Exits with 0 if every check passed.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_terminal import VmTerminal  # noqa: E402
import harness  # noqa: E402

failures = 0


def check(ok, what):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1


vm = VmTerminal()
blite = vm.path('blite-win-x64.exe')
for code_page in ('437', '65001', '850'):
    shown = vm.ssh('chcp %s >nul && "%s" --version >nul && chcp' % (code_page, blite)).strip()
    check(shown == 'Active code page: %s' % code_page, 'after blite --version with code page %s: %s' % (code_page, shown))

    os.environ['BL_BIN'] = 'ssh'
    e = harness.Ed(['-tt', '-o', 'LogLevel=ERROR', '-o', 'BatchMode=yes', vm.host,
                    'chcp %s >nul && "%s" --no-restore --autosave off & chcp & echo END' % (code_page, blite)], options='')
    try:
        e.send(harness.alt('x'))
        try:
            e.wait_screen(lambda ed: any(line.strip() == 'END' for line in ed.screen.display), 'the command line after Blite', 10)
        except AssertionError:
            pass
        lines = [line.strip() for line in e.screen.display if line.startswith('Active code page')]
        check(lines == ['Active code page: %s' % code_page], 'after editing, Alt+X, with code page %s: %s' % (code_page, lines))
    finally:
        e.close()
vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
