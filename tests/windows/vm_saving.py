"""
Checks saving from Blite on Windows, in the Windows VM over SSH (vm_terminal.py; CONTRIBUTING.md, "Testing on Windows in a
virtual machine"): a hidden file stays hidden, a hard link stays a link, and a file that another program holds open without
sharing gives the error popup, after which Enter asks for a name and saves under the same one once the file is free. What
fs_save_file does below that, save_test.c checks. Run it on the Linux side, after `make windows`:

    python3 tests/windows/vm_saving.py

Exits with 0 if every check passed.
"""
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vm_console import ssh_options  # noqa: E402
from vm_terminal import VmTerminal  # noqa: E402
from harness import alt  # noqa: E402

failures = 0


def check(ok, what, e=None):
    global failures
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        failures += 1
        if e is not None:
            print('\n'.join(line.rstrip() for line in e.screen.display if line.strip()))


def screen_text(e):
    return '\n'.join(e.screen.display)


class FileLock:
    """
    Holds a file in the VM open without sharing, as an editor or a virus scanner can, until release() or for 60 seconds at most,
    so that a test that breaks off leaves nothing behind. Input over SSH doesn't reach the script, so a flag file releases it.
    """

    def __init__(self, vm, path):
        self.vm, self.flag = vm, path + '.release'
        vm.ssh('if exist "%s" del "%s"' % (self.flag, self.flag))
        script = ("$f = [IO.File]::Open('%s', 'Open', 'ReadWrite', 'None'); Write-Output LOCKED; [Console]::Out.Flush(); "
                  "$end = (Get-Date).AddSeconds(60); "
                  "while (-not (Test-Path '%s') -and (Get-Date) -lt $end) { Start-Sleep -Milliseconds 100 }; "
                  "$f.Close()" % (path, self.flag))
        self.process = subprocess.Popen(['ssh'] + ssh_options() + [vm.host,
                                         'powershell -NoProfile -Command "%s"' % script],
                                        stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)
        line = self.process.stdout.readline()
        if line.strip() != b'LOCKED':
            self.process.kill()
            raise RuntimeError('could not lock %s: %r' % (path, line))

    def release(self):
        if self.process.poll() is None:
            self.vm.ssh('type nul > "%s"' % self.flag)
            self.process.wait(timeout=30)
        self.vm.ssh('if exist "%s" del "%s"' % (self.flag, self.flag))


vm = VmTerminal()
vm.empty_folder('save')
vm.copy_in({'hidden.txt': 'hidden\r\n', 'target.txt': 'linked\r\n', 'locked.txt': 'locked\r\n'}, 'save')
folder = vm.path('save')
vm.ssh('attrib +h %s\\hidden.txt && mklink /H %s\\link.txt %s\\target.txt >nul' % (folder, folder, folder))

e = vm.ed(['hidden.txt', 'link.txt', 'locked.txt'], cwd='save')
lock = None
try:
    e.send('x', alt('w'))
    e.wait_status('Write successful.')
    attributes = vm.ssh('attrib %s\\hidden.txt' % folder).split('C:')[0].split()
    check(vm.read_file('save/hidden.txt') == b'xhidden\r\n' and 'H' in attributes,
          'a hidden file is saved and stays hidden: %s' % attributes, e)

    e.send(alt('n'), 'y', alt('w'))
    e.wait_status('Write successful.')
    links = vm.ssh('fsutil hardlink list %s\\target.txt' % folder).split()
    check(vm.read_file('save/target.txt') == b'ylinked\r\n' and len(links) == 2,
          'saving through a hard link changes the file and keeps both names: %s' % links, e)

    e.send(alt('n'))
    lock = FileLock(vm, '%s\\locked.txt' % folder)
    e.send('z', alt('w'))
    e.wait_screen(lambda ed: 'The buffer is not saved.' in screen_text(ed), 'the error popup', 10)
    # The reason in the words Linux would use for it too (error_reason.h), not Windows' number: "error 32" before.
    check('Write failed: File in use by another program. The buffer is not saved.' in
          ' '.join(screen_text(e).replace('║', ' ').split()), 'a file held open by another program gives the error popup', e)
    lock.release()
    check(vm.read_file('save/locked.txt') == b'locked\r\n', 'and the file is left as it was', e)
    e.send('\r')
    asked = 'Enter new output file name: locked.txt'
    try:
        e.wait_screen(lambda ed: asked in ed.status(), 'the question for a name')
    except AssertionError:
        pass
    check(asked in e.status(), 'Enter asks for a name, the same one given', e)
    e.send('\r')
    e.wait_status('Write successful.')
    check(vm.read_file('save/locked.txt') == b'zlocked\r\n', 'and saves under it once the file is free', e)
finally:
    if lock is not None:
        lock.release()
    e.close()
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
