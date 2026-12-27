"""
Drives Blite in a real console window in the Windows VM, from the Linux side (CONTRIBUTING.md, "Testing on Windows in a virtual
machine"): copies files in, starts Blite on the test account's desktop (the scheduled task BliteConsole), presses keys with
`virsh send-key`, reads the screen with console-dump (the task BliteDump) and stops Blite again. It needs the VM set up as
CONTRIBUTING.md tells, `ssh win11-vm` working without a password, and `make windows windows-tests` built.

    from vm_console import VmConsole
    vm = VmConsole()
    vm.start({'a.txt': 'one\\r\\ntwo\\r\\n'}, ['a.txt'])
    vm.keys('down', 'alt+l', 'kp+')
    assert vm.screen().rows[1] == 'two'
    vm.stop()

Keys go to the window with the focus, so nothing else may be open on the test account's desktop while a test runs.
"""
import base64
import os
import subprocess
import tempfile
import time

REPOSITORY = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# Linux's names for keys (virsh send-key's default code set), by position: Windows' keyboard layout makes characters of them.
KEYS = {
    'enter': 'KEY_ENTER', 'esc': 'KEY_ESC', 'tab': 'KEY_TAB', 'backspace': 'KEY_BACKSPACE', 'space': 'KEY_SPACE',
    'up': 'KEY_UP', 'down': 'KEY_DOWN', 'left': 'KEY_LEFT', 'right': 'KEY_RIGHT',
    'home': 'KEY_HOME', 'end': 'KEY_END', 'pgup': 'KEY_PAGEUP', 'pgdn': 'KEY_PAGEDOWN', 'ins': 'KEY_INSERT', 'del': 'KEY_DELETE',
    'kp+': 'KEY_KPPLUS', 'kp-': 'KEY_KPMINUS', 'kp*': 'KEY_KPASTERISK', 'kp/': 'KEY_KPSLASH', 'kpenter': 'KEY_KPENTER',
    'kp0': 'KEY_KP0', 'kp1': 'KEY_KP1', 'kp2': 'KEY_KP2', 'kp3': 'KEY_KP3', 'kp4': 'KEY_KP4', 'kp5': 'KEY_KP5', 'kp6': 'KEY_KP6',
    'kp7': 'KEY_KP7', 'kp8': 'KEY_KP8', 'kp9': 'KEY_KP9', 'kp.': 'KEY_KPDOT',
    'ctrl': 'KEY_LEFTCTRL', 'shift': 'KEY_LEFTSHIFT', 'alt': 'KEY_LEFTALT', 'altgr': 'KEY_RIGHTALT',
}
# The keys between the letters, by their names on a US keyboard; what they type depends on the layout (on a Danish one, minus is
# +, semicolon æ, and 102nd the extra key left of Z, < > \).
KEYS.update({'minus': 'KEY_MINUS', 'equal': 'KEY_EQUAL', 'leftbrace': 'KEY_LEFTBRACE', 'rightbrace': 'KEY_RIGHTBRACE',
             'semicolon': 'KEY_SEMICOLON', 'apostrophe': 'KEY_APOSTROPHE', 'grave': 'KEY_GRAVE', 'backslash': 'KEY_BACKSLASH',
             'comma': 'KEY_COMMA', 'dot': 'KEY_DOT', 'slash': 'KEY_SLASH', '102nd': 'KEY_102ND'})
KEYS.update({'f%d' % n: 'KEY_F%d' % n for n in range(1, 13)})
KEYS.update({c: 'KEY_' + c.upper() for c in 'abcdefghijklmnopqrstuvwxyz0123456789'})


class Screen:
    """What console-dump read: size, cursor, the rows' text, and (with colors) two hex digits per cell."""

    def __init__(self, text):
        lines = text.split('\n')
        if lines and lines[-1] == '':
            lines.pop()
        if not lines or lines[0].startswith('error: ') or lines[0] != 'console-dump 1':
            raise RuntimeError('console-dump: ' + (lines[0] if lines else 'empty output'))
        size = lines[1].split()
        cursor = lines[2].split()
        self.columns, self.height = int(size[1]), int(size[2])
        self.cursor = (int(cursor[1]), int(cursor[2]))  # row, column, from 0
        self.cursor_shown = cursor[3] == 'shown'
        self.rows = lines[4:4 + self.height]
        self.colors = lines[5 + self.height:5 + 2 * self.height] if len(lines) > 4 + self.height else None

    @property
    def status(self):
        """The status line (the last row)."""
        return self.rows[-1]

    def __eq__(self, other):
        return isinstance(other, Screen) and (self.rows, self.cursor, self.colors) == (other.rows, other.cursor, other.colors)

    def __str__(self):
        return '\n'.join(self.rows) + '\ncursor: %s' % (self.cursor,)


class VmConsole:
    def __init__(self, host='win11-vm', domain='win11', folder='C:\\BliteTest',
                 blite=os.path.join(REPOSITORY, 'dist', 'blite-win-x64.exe'),
                 dump=os.path.join(REPOSITORY, 'dist', 'tests', 'console-dump-win-x64.exe')):
        self.host, self.domain, self.folder = host, domain, folder
        self.virsh = ['virsh', '-q', '-c', 'qemu:///system']
        for path in (blite, dump):
            if not os.path.exists(path):
                raise RuntimeError('%s is missing: make windows windows-tests' % path)
        self.copy_in({'blite-win-x64.exe': open(blite, 'rb').read(), 'console-dump-win-x64.exe': open(dump, 'rb').read(),
                      'dump.ps1': DUMP_SCRIPT.replace('\n', '\r\n').encode('ascii')})
        dump_command = '%s\\console-dump-win-x64.exe --colors %s\\screen.txt' % (folder, folder)
        self.ssh('schtasks /create /tn BliteConsole /tr %s\\run.cmd /sc once /st 00:00 /sd 01/01/2030 /it /f >nul && '
                 'schtasks /create /tn BliteDump /tr "%s" /sc once /st 00:00 /sd 01/01/2030 /it /f >nul' % (folder, dump_command))

    def ssh(self, command):
        """Runs a cmd command line in the VM; returns its output, raises if it fails."""
        result = subprocess.run(['ssh', '-o', 'LogLevel=ERROR', '-o', 'BatchMode=yes', self.host, command],
                                capture_output=True, timeout=60)
        if result.returncode != 0:
            output = (result.stdout + result.stderr).decode(errors='replace')
            raise RuntimeError('ssh %s: exit %d: %s' % (command, result.returncode, output))
        return result.stdout.decode('utf-8', errors='replace')

    def copy_in(self, files):
        """Writes files (name: str or bytes) into the test folder; a str is written as UTF-8, its line ends as they are."""
        staging = tempfile.mkdtemp(prefix='vm-console-')
        paths = []
        try:
            for name, content in files.items():
                path = os.path.join(staging, name)
                with open(path, 'wb') as file:
                    file.write(content.encode('utf-8') if isinstance(content, str) else content)
                paths.append(path)
            target = '%s:%s/' % (self.host, self.folder.replace('\\', '/'))
            scp = ['scp', '-q', '-o', 'LogLevel=ERROR', '-o', 'BatchMode=yes']
            subprocess.run(scp + paths + [target], check=True, timeout=120)
        finally:
            for path in paths:
                os.remove(path)
            os.rmdir(staging)

    def read_file(self, name):
        """A file of the test folder, as bytes."""
        script = '[Convert]::ToBase64String([IO.File]::ReadAllBytes(\'%s\\%s\'))' % (self.folder, name)
        return base64.b64decode(self.ssh('powershell -NoProfile -Command "%s"' % script).strip())

    def start(self, files, arguments, options='--no-borders --no-restore --autosave off'):
        """
        Stops any Blite, writes files into the test folder, and starts Blite in a console window there with options and
        arguments (file names, relative to the folder); returns its first screen.
        """
        self.stop()
        run = '@echo off\r\ncd /d %s\r\nstart "Blite" conhost.exe %s\\blite-win-x64.exe %s %s\r\n' % (
            self.folder, self.folder, options, ' '.join(arguments))
        self.copy_in(dict(files, **{'run.cmd': run}))
        self.ssh('schtasks /run /tn BliteConsole >nul')
        end = time.time() + 20
        while True:
            try:
                screen = self.screen()
                if screen.status.strip():
                    return screen
            except RuntimeError:
                pass  # not running yet
            if time.time() > end:
                raise RuntimeError('Blite has not drawn its screen after 20 seconds')
            time.sleep(0.5)

    def stop(self):
        """Stops every Blite of the test account, unsaved changes and all."""
        self.ssh('powershell -NoProfile -Command "Get-Process blite-win-x64 -ErrorAction SilentlyContinue | '
                 'ForEach-Object { $_.Kill(); $_.WaitForExit(5000) | Out-Null }; exit 0"')

    def keys(self, *names):
        """
        Presses keys one after another: 'down', 'kp+', 'f5', or chords such as 'alt+l', 'ctrl+pgdn', 'altgr+2' (KEYS has the
        names; a letter or digit is the key at its place on a US keyboard).
        """
        for name in names:
            parts = name.split('+') if name not in KEYS else [name]
            if parts[-1] == '' and name.endswith('+'):
                parts = parts[:-2] + [parts[-2] + '+']  # 'alt+kp+'
            codes = [KEYS[part] for part in parts]
            subprocess.run(self.virsh + ['send-key', self.domain] + codes, check=True, capture_output=True, timeout=30)
            time.sleep(0.05)

    def type(self, text):
        """Types lowercase letters, digits and spaces (by their places on a US keyboard, as keys() does)."""
        self.keys(*['space' if c == ' ' else c for c in text])

    def screen(self, settle=True):
        """Reads the screen; with settle, reads again until two readings agree, so that the last key has been handled."""
        screen = self.read_screen()
        for _ in range(10 if settle else 0):
            again = self.read_screen()
            if again == screen:
                break
            screen = again
        return screen

    def read_screen(self):
        output = self.ssh('powershell -NoProfile -ExecutionPolicy Bypass -File %s\\dump.ps1' % self.folder)
        return Screen(base64.b64decode(output.strip()).decode('utf-8'))


# Runs console-dump through its task on the desktop, waits for the file and writes it as base64, which passes through any
# console code page unchanged. The file can't always be read at once after it appears (Windows Defender scans new files), so the
# reading is tried again until it works.
DUMP_SCRIPT = r'''$file = Join-Path $PSScriptRoot 'screen.txt'
Remove-Item $file -ErrorAction SilentlyContinue
schtasks /run /tn BliteDump | Out-Null
$end = (Get-Date).AddSeconds(10)
$bytes = $null
while ($null -eq $bytes) {
    if (Test-Path $file) {
        try { $bytes = [IO.File]::ReadAllBytes($file) } catch { $bytes = $null }
    }
    if ($null -eq $bytes) {
        if ((Get-Date) -gt $end) {
            $bytes = [Text.Encoding]::UTF8.GetBytes("error: screen.txt could not be read within 10 seconds`n")
        } else {
            Start-Sleep -Milliseconds 50
        }
    }
}
Write-Output ([Convert]::ToBase64String($bytes))
'''
