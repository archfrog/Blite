"""
Checks a file whose path is longer than Windows' MAX_PATH (260), in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md,
"Testing on Windows in a virtual machine"): Blite opens it, saves it and reloads it when another program changes it; given as
\\\\?\\C:\\..., as File Explorer hands it over, it is the same file as C:\\..., and Tab at Alt+E completes in its folder. Windows
allows such paths only with LongPathsEnabled set in the registry (set in the VM by an administrator; the manual's "Long paths on
Windows") and a long-path-aware manifest, which blite.exe has (src/resources/blite.manifest); without the registry setting the test
is skipped. The folders are made and removed with \\\\?\\ paths, as Windows PowerShell 5.1 can't use long ones. Run it on the Linux
side, after `make windows`:

    python3 tests/windows/vm_long_paths.py

Exits with 0 if every check passed (or the test was skipped).
"""
import base64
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


vm = VmTerminal()
enabled = vm.powershell('(Get-ItemProperty HKLM:\\SYSTEM\\CurrentControlSet\\Control\\FileSystem).LongPathsEnabled').strip()
if enabled != '1':
    print('SKIP  LongPathsEnabled is not set in the VM (%r): an administrator must set it (the manual\'s "Long paths on '
          'Windows")' % enabled)
    sys.exit(0)

top = vm.path('long')
deep = '\\'.join('folder%02d_abcdefghijklmnopqrstuvwxyz' % i for i in range(8))
name = deep + '\\deep.txt'
full = '%s\\%s' % (top, name)
vm.ssh('if exist %s rmdir /s /q \\\\?\\%s' % (top, top))
vm.powershell("New-Item -ItemType Directory -Force -Path '\\\\?\\%s\\%s' | Out-Null\n"
              "[IO.File]::WriteAllText('\\\\?\\%s', \"deep`r`n\")" % (top, deep, full))


def read_back():
    """The file's bytes, through base64, as PowerShell's output ends with a line break of its own."""
    return base64.b64decode(vm.powershell("[Convert]::ToBase64String([IO.File]::ReadAllBytes('\\\\?\\%s'))" % full).strip())


e = vm.ed([name], cwd='long')
try:
    title = e.screen.display[0].strip(' ═')
    check(e.line(1) == 'deep' and len(full) > 300, 'a file %d characters deep opens: %r' % (len(full), e.line(1)), e)
    check(title.endswith('deep.txt'), 'with its path in the title: %s' % title, e)
    e.type('more ')
    e.send(alt('w'))
    e.wait_status('Write successful')
    saved = read_back()
    check(saved == b'more deep\r\n', 'and saves: %r' % saved, e)
    vm.powershell("[IO.File]::WriteAllText('\\\\?\\%s', \"changed`r`n\")" % full)
    e.wait_status('reloaded', 10)
    message = re.split(r'\s{2,}', e.status().strip())[0]
    check(e.line(1) == 'changed', 'and is reloaded when another program changes it: %r' % message, e)
finally:
    e.close()

# File Explorer hands such a file over as \\?\C:\...: Blite drops the prefix, so that the title, Tab and the buffer list work.
e = vm.ed(['\\\\?\\' + full], cwd='')
try:
    title = e.screen.display[0].strip(' ═')
    check(title.startswith('C:\\') and title.endswith('deep.txt'), 'given as \\\\?\\C:\\...: the title has C:\\...: %s' % title, e)
    e.send(alt('e'))
    e.wait_status('File:')
    e.send(K['tab'])
    check('File: deep.txt' in e.status(), 'Tab at Alt+E completes the deep folder\'s only file: %r' % e.status().strip(), e)
    e.send(K['esc'])
    e.send(alt('e'))
    e.wait_status('File:')
    e.type(full)
    e.send(K['enter'])
    e.send(alt('b'))
    rows = [line for line in e.screen.display if ') ' in line and '║' in line]
    e.send(K['esc'])
    check(len(rows) == 1, 'the same file as C:\\... is the same buffer: %d in the list' % len(rows), e)
finally:
    e.close()
    vm.stop()
    vm.ssh('rmdir /s /q \\\\?\\%s' % top)

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
