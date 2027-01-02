"""
Checks a file whose path is longer than Windows' MAX_PATH (260), in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md,
"Testing on Windows in a virtual machine"): Blite opens it, saves it and reloads it when another program changes it; given as
\\\\?\\C:\\..., as File Explorer hands it over, it is the same file as C:\\..., and Tab at Alt+E completes in its folder; the Alt+Z
shell (cmd.exe here) says that it can't start in its folder. All of it twice: with blite.exe, whose manifest makes it long-path
aware, and with a build without the manifest (dist/tests/blite-short-paths-win-x64.exe), which Windows treats as it treats
every program on a Windows without LongPathsEnabled (set in the VM by an administrator): both work, the second through the
\\\\?\\ form of long paths (platform/windows_path.h). F10 cd into the folder works only with the first, and then F10 run says
that cmd.exe can't run there. The folders are made and removed with \\\\?\\ paths, as Windows PowerShell 5.1 can't use long
ones. Run it on the Linux side, after `make windows dist/tests/blite-short-paths-win-x64.exe`:

    python3 tests/windows/vm_long_paths.py

Exits with 0 if every check passed.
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


REPOSITORY = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BUILDS = [('blite.exe, long-path aware', os.path.join(REPOSITORY, 'dist', 'blite-win-x64.exe'), True),
          ('without the manifest', os.path.join(REPOSITORY, 'dist', 'tests', 'blite-short-paths-win-x64.exe'), False)]

vm = VmTerminal()
enabled = vm.powershell('(Get-ItemProperty HKLM:\\SYSTEM\\CurrentControlSet\\Control\\FileSystem).LongPathsEnabled').strip()
print('LongPathsEnabled in the VM: %r' % enabled)
top = vm.path('long')
deep = '\\'.join('folder%02d_abcdefghijklmnopqrstuvwxyz' % i for i in range(8))
name = deep + '\\deep.txt'
full = '%s\\%s' % (top, name)


def make_files():
    vm.ssh('if exist %s rmdir /s /q \\\\?\\%s' % (top, top))
    vm.powershell("New-Item -ItemType Directory -Force -Path '\\\\?\\%s\\%s' | Out-Null\n"
                  "[IO.File]::WriteAllText('\\\\?\\%s', \"deep`r`n\")" % (top, deep, full))


def read_back():
    """The file's bytes, through base64, as PowerShell's output ends with a line break of its own."""
    return base64.b64decode(vm.powershell("[Convert]::ToBase64String([IO.File]::ReadAllBytes('\\\\?\\%s'))" % full).strip())


def message(e):
    return re.split(r'\s{2,}', e.status().strip())[0]


def f10(e, command):
    e.send(K['f10'])
    e.wait_status('Command:')
    e.type(command)
    e.send(K['enter'])


def check_build(label, is_long_path_aware):
    print('-- %s' % label)
    make_files()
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
        check(e.line(1) == 'changed', 'and is reloaded when another program changes it: %r' % message(e), e)
        e.send(alt('z'))
        e.wait_screen(lambda ed: 'cmd.exe' in ed.status() or 'exit' in ' '.join(ed.screen.display), 'the shell or its refusal')
        refused = 'cmd.exe cannot start in a folder of 260 characters or more' in e.status()
        if not refused:
            e.type('exit\r')  # a shell did start: leave it
        check(refused, 'Alt+Z in its folder: %r' % message(e), e)
        f10(e, 'cd ' + top + '\\' + deep)
        e.wait_screen(lambda ed: message(ed) != '', 'the answer to cd')
        # The folder, shortened to fit the status line as the title is: its start and its end.
        entered = message(e).startswith('C:\\…\\') and message(e).endswith('\\folder07_abcdefghijklmnopqrstuvwxyz')
        if is_long_path_aware and enabled == '1':
            check(entered, 'F10 cd into its folder: %r' % message(e)[-60:], e)
            f10(e, 'run dir /b')
            e.wait_status('cmd.exe', 10)
            check('cmd.exe cannot run commands in a folder of 260 characters or more' in e.status(),
                  '  and F10 run there says why not: %r' % message(e), e)
        else:
            check(not entered and message(e) != '', 'F10 cd into its folder says why not: %r' % message(e), e)
    finally:
        e.close()

    # File Explorer hands such a file over as \\?\C:\...: Blite drops the prefix, so that the title, Tab and the buffer list work.
    e = vm.ed(['\\\\?\\' + full], cwd='')
    try:
        title = e.screen.display[0].strip(' ═')
        check(title.startswith('C:\\') and title.endswith('deep.txt'), 'given as \\\\?\\C:\\...: the title has C:\\...: %s' % title,
              e)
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


try:
    for label, blite, is_long_path_aware in BUILDS:
        vm.stop()
        vm.copy_in({'blite-win-x64.exe': open(blite, 'rb').read()})
        check_build(label, is_long_path_aware)
finally:
    vm.stop()
    vm.copy_in({'blite-win-x64.exe': open(BUILDS[0][1], 'rb').read()})  # as the next test expects it
    vm.ssh('rmdir /s /q \\\\?\\%s' % top)

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
