"""
Checks Blite and Windows' console control events, in a real console window in the Windows VM (vm_console.py; CONTRIBUTING.md,
"Testing on Windows in a virtual machine"): Ctrl+Break is ignored (Mikael's choice), and during F10 `run` Ctrl+C and Ctrl+Break
stop the command, not Blite, and so does Ctrl+Break in the Alt+Z shell; closing the console window makes Blite write a recovery
file for a modified buffer, leave the file itself alone and exit, and the next Blite offers the changes back (y restores, d deletes
the recovery file). Run it on the Linux side, after `make windows windows-tests`:

    python3 tests/windows/vm_recovery.py

Exits with 0 if every check passed.
"""
import os
import re
import sys
import time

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


def running(vm):
    return int(vm.powershell('@(Get-Process blite-win-x64 -ErrorAction SilentlyContinue).Count').strip())


def wait_ended(vm, seconds=10):
    """Whether Blite has ended within seconds."""
    end = time.time() + seconds
    while running(vm) > 0:
        if time.time() > end:
            return False
        time.sleep(0.5)
    return True


def recovery_files(vm):
    folder = '%s\\Blite\\recovery' % vm.state_folder()
    script = ("if (Test-Path -LiteralPath '%s') {\n"
              "    Get-ChildItem -LiteralPath '%s' -Filter *.recovery | ForEach-Object { $_.Name }\n"
              "}" % (folder, folder))
    return vm.powershell(script).split()


def asks_recovery(screen):
    return any('Recovery' in row and '╔' in row for row in screen.rows)


vm = VmConsole()
try:
    vm.start({'r.txt': 'one\r\n'}, ['r.txt'])
    vm.keys('x')
    vm.screen()
    vm.keys('ctrl+pause')
    vm.keys('y')
    screen = vm.screen()
    check(running(vm) == 1 and screen.rows[1] == 'xyone', 'Ctrl+Break is ignored: Blite goes on', screen)
    check(recovery_files(vm) == [], 'and writes no recovery file: %s' % recovery_files(vm))

    # A command that Ctrl+C and Ctrl+Break both stop: ping takes Ctrl+Break for "show the statistics so far", and PowerShell for
    # "break into the debugger", and they go on. (cmd's own dir /s /a /b C:\ would do too.)
    command = 'run timeout /t 30 /nobreak'
    for interrupt in ('ctrl+c', 'ctrl+pause'):
        vm.keys('f10')
        vm.type(command)
        vm.keys('enter')
        time.sleep(4)
        vm.keys(interrupt)
        screen = vm.wait_screen(lambda s: 'stopped' in s.status or 'Exit status' in s.status, 20)
        message = re.split(r'\s{2,}', screen.status.strip())[0]
        ended = message == 'The command was stopped.' or message.startswith('Exit status')
        check(ended and running(vm) == 1, '%s during F10 run stops the command, not Blite: %s' % (interrupt, message), screen)
        vm.keys('alt+n')
        vm.screen()
    # In the Alt+Z shell: Ctrl+Break at its prompt and in a command it runs, then exit back to Blite.
    vm.keys('alt+z')
    vm.wait_screen(lambda s: any(row.rstrip().endswith('>') for row in s.rows), 20)
    vm.keys('ctrl+pause')
    vm.type('timeout /t 30 /nobreak')
    vm.keys('enter')
    time.sleep(4)
    vm.keys('ctrl+pause')
    time.sleep(2)
    vm.type('exit')
    vm.keys('enter')
    screen = vm.wait_screen(lambda s: 'Line:' in s.status, 20)
    check(running(vm) == 1 and 'Line:' in screen.status, 'Ctrl+Break in the Alt+Z shell stops its command, not Blite', screen)
    screen = vm.screen()
    if not screen.rows[0].strip(' ═').endswith('r.txt*'):
        vm.keys('alt+b')
        vm.type('r.txt')
        vm.keys('enter')
        screen = vm.screen()
    check(screen.rows[1] == 'xyone', 'and r.txt is still there, as it was', screen)

    vm.keys('alt+space', 'c')
    check(wait_ended(vm), 'closing the console window ends Blite')
    files = recovery_files(vm)
    check(len(files) == 1 and files[0].startswith('r.txt-'), 'having written a recovery file for the modified buffer: %s' % files)
    check(vm.read_file('r.txt') == b'one\r\n', 'and left the file alone')

    screen = vm.start({}, ['r.txt'], keep_state=True)
    check(asks_recovery(screen) and 'r.txt has unsaved changes from' in ' '.join(screen.rows),
          'the next Blite asks whether to restore the changes', screen)
    vm.keys('y')
    screen = vm.screen()
    check(screen.rows[1] == 'xyone' and screen.rows[0].strip(' ═').endswith('r.txt*'), 'y restores them, modified', screen)

    vm.keys('alt+space', 'c')
    check(wait_ended(vm) and len(recovery_files(vm)) == 1, 'closing the window again writes a recovery file again')
    screen = vm.start({}, ['r.txt'], keep_state=True)
    check(asks_recovery(screen), 'the next Blite asks again', screen)
    vm.keys('d')
    screen = vm.screen()
    check(screen.rows[1] == 'one' and not asks_recovery(screen), 'd keeps the file as it is', screen)
    check(recovery_files(vm) == [], 'and deletes the recovery file: %s' % recovery_files(vm), screen)
    check(vm.read_file('r.txt') == b'one\r\n', 'and the file was never changed')
finally:
    vm.stop()

print('all ok' if failures == 0 else '%d failed' % failures)
sys.exit(0 if failures == 0 else 1)
