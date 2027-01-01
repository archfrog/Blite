"""
Drives Blite in a real console window in the Windows VM, from the Linux side (CONTRIBUTING.md, "Testing on Windows in a virtual
machine"): copies files in, starts Blite on the test account's desktop (the scheduled task BliteConsole), presses keys with
key-sender (the task BliteKeys), reads the screen with console-dump (the task BliteDump) and stops Blite again, all from inside
the VM, so that nothing reaches the host. It needs the VM set up as CONTRIBUTING.md tells, `ssh win11-vm` working without a
password, and `make windows windows-tests` built.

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
import shutil
import subprocess
import tempfile
import time

REPOSITORY = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# The keys by their scan codes (set 1, as key-sender takes them: "e0" before an extended one), by position: Windows' keyboard
# layout makes characters of them, as of a real keyboard's. A letter or digit is the key at its place on a US keyboard.
KEYS = {
    'esc': '01', 'backspace': '0e', 'tab': '0f', 'enter': '1c', 'space': '39',
    'up': 'e048', 'down': 'e050', 'left': 'e04b', 'right': 'e04d',
    'home': 'e047', 'end': 'e04f', 'pgup': 'e049', 'pgdn': 'e051', 'ins': 'e052', 'del': 'e053',
    'kp+': '4e', 'kp-': '4a', 'kp*': '37', 'kp/': 'e035', 'kpenter': 'e01c',
    'kp0': '52', 'kp1': '4f', 'kp2': '50', 'kp3': '51', 'kp4': '4b', 'kp5': '4c', 'kp6': '4d', 'kp7': '47', 'kp8': '48',
    'kp9': '49', 'kp.': '53',
    'pause': 'v13', 'ctrl': '1d', 'shift': '2a', 'alt': '38', 'altgr': 'e038',
}
# The keys between the letters, by their names on a US keyboard; what they type depends on the layout (on a Danish one, minus is
# +, semicolon æ, and 102nd the extra key left of Z, < > \).
KEYS.update({'minus': '0c', 'equal': '0d', 'leftbrace': '1a', 'rightbrace': '1b', 'semicolon': '27', 'apostrophe': '28',
             'grave': '29', 'backslash': '2b', 'comma': '33', 'dot': '34', 'slash': '35', '102nd': '56'})
KEYS.update({'f%d' % n: '%02x' % (0x3a + n) for n in range(1, 11)})
KEYS.update({'f11': '57', 'f12': '58'})
KEYS.update(dict(zip('1234567890', ['%02x' % code for code in range(0x02, 0x0c)])))
KEYS.update(dict(zip('qwertyuiop', ['%02x' % code for code in range(0x10, 0x1a)])))
KEYS.update(dict(zip('asdfghjkl', ['%02x' % code for code in range(0x1e, 0x27)])))
KEYS.update(dict(zip('zxcvbnm', ['%02x' % code for code in range(0x2c, 0x33)])))
# Ctrl+Pause is Break, which a keyboard sends as a key of its own (E0 46), not as Pause.
BREAK = 'e046'
# The keys for punctuation on the Danish layout, which the VM has (CONTRIBUTING.md): what type() needs for paths and the like.
DANISH = {'\\': 'altgr+102nd', '.': 'dot', ',': 'comma', '-': 'slash', '_': 'shift+slash', ':': 'shift+dot', '/': 'shift+7',
          '+': 'minus', '*': 'shift+backslash', '=': 'shift+0', '$': 'altgr+4', '@': 'altgr+2'}


def terminal_command(folder):
    """
    The program that opens the window Blite runs in, from VM_TERMINAL: "conhost" (the default; the classic console window) or "wt"
    (Windows Terminal, Windows 11's default, whose keys reach Blite through ConPTY; vm_tests.py runs the keyboard tests in both).
    Windows Terminal starts in its own folder unless told (-d), and Blite's command ends with "& exit 0", so that it closes its
    tab also when stop() kills Blite.
    """
    terminal = os.environ.get('VM_TERMINAL', 'conhost')
    if terminal == 'conhost':
        return 'conhost.exe'
    if terminal == 'wt':
        return 'wt.exe -w new -d %s' % folder
    raise RuntimeError('VM_TERMINAL must be conhost or wt, not %r' % terminal)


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


def code_page_command():
    """
    The command that sets the console's code page before Blite starts, from VM_CODE_PAGE (65001 for UTF-8, as many set with
    chcp; vm_tests.py runs every test with Windows' default and with 65001), followed by "&&"; "" for the default.
    """
    code_page = os.environ.get('VM_CODE_PAGE', '')
    if not code_page:
        return ''
    if not code_page.isdigit():
        raise RuntimeError('VM_CODE_PAGE must be a number, not %r' % code_page)
    return 'chcp %s >nul && ' % code_page


def ssh_options():
    """
    The options of every ssh and scp to the VM: no questions, no chatter, and one connection that all of them share, as a login of
    its own costs about 0.2 seconds, ten times a call over a shared one. The first call opens it; it closes a minute after the
    last.
    """
    control = os.path.join(tempfile.gettempdir(), 'vm-ssh-%C')
    return ['-o', 'LogLevel=ERROR', '-o', 'BatchMode=yes', '-o', 'ControlMaster=auto', '-o', 'ControlPath=' + control,
            '-o', 'ControlPersist=60']


class Vm:
    """
    What every test in the VM needs: commands over SSH, the test folder (Blite is copied there), files in and out, and stopping
    Blite. VmConsole runs Blite in a console window; vm_terminal.VmTerminal over SSH.
    """

    def __init__(self, host='win11-vm', folder='C:\\BliteTest', blite=os.path.join(REPOSITORY, 'dist', 'blite-win-x64.exe')):
        self.host, self.folder = host, folder
        if not os.path.exists(blite):
            raise RuntimeError('%s is missing: make windows' % blite)
        self.stop()  # a running Blite keeps its .exe from being replaced
        self.copy_in({'blite-win-x64.exe': open(blite, 'rb').read()})

    def ssh(self, command):
        """Runs a cmd command line in the VM; returns its output, raises if it fails."""
        result = subprocess.run(['ssh'] + ssh_options() + [self.host, command],
                                capture_output=True, timeout=60)
        if result.returncode != 0:
            output = (result.stdout + result.stderr).decode(errors='replace')
            raise RuntimeError('ssh %s: exit %d: %s' % (command, result.returncode, output))
        return result.stdout.decode('utf-8', errors='replace')

    def powershell(self, script):
        """
        Runs a PowerShell script in the VM; returns its output. The script goes as base64 UTF-16, as Windows' SSH server passes
        a command line on lossily (a name with ø in it arrives with o): use this, not ssh(), for anything that isn't ASCII.
        """
        prelude = '$ErrorActionPreference = "Stop"\n[Console]::OutputEncoding = [Text.Encoding]::UTF8\n'
        encoded = base64.b64encode((prelude + script).encode('utf-16-le')).decode('ascii')
        return self.ssh('powershell -NoProfile -NonInteractive -EncodedCommand ' + encoded)

    def path(self, name):
        """The Windows path of name (with / or \\ between folders) in the test folder."""
        return self.folder + '\\' + name.replace('/', '\\') if name else self.folder

    def empty_folder(self, name):
        """Makes the folder name in the test folder, emptied of whatever an earlier test left there."""
        path = self.path(name).replace("'", "''")
        self.powershell("if (Test-Path -LiteralPath '%s') { Remove-Item -LiteralPath '%s' -Recurse -Force }\n"
                        "New-Item -ItemType Directory -Path '%s' | Out-Null" % (path, path, path))

    def make_folder(self, name):
        """Makes the folder name (with folders above it as needed) in the test folder; any name, ø and all."""
        self.powershell("New-Item -ItemType Directory -Force -Path '%s' | Out-Null" % self.path(name).replace("'", "''"))

    def copy_in(self, files, folder=''):
        """
        Writes files (name: str or bytes; a name may have folders, with /, which are made) into folder in the test folder; a str
        is written as UTF-8, its line ends as they are.
        """
        staging = tempfile.mkdtemp(prefix='vm-console-')
        try:
            by_folder = {}
            for name, content in files.items():
                inner, _, base = name.rpartition('/')
                local = os.path.join(staging, inner)
                os.makedirs(local, exist_ok=True)
                with open(os.path.join(local, base), 'wb') as file:
                    file.write(content.encode('utf-8') if isinstance(content, str) else content)
                by_folder.setdefault(inner, []).append(os.path.join(local, base))
            scp = ['scp', '-q'] + ssh_options()
            for inner, paths in by_folder.items():
                target = self.path('/'.join(part for part in (folder, inner) if part))
                if inner:
                    self.make_folder('/'.join(part for part in (folder, inner) if part))
                subprocess.run(scp + paths + ['%s:%s/' % (self.host, target.replace('\\', '/'))], check=True, timeout=120)
        finally:
            shutil.rmtree(staging)

    def read_file(self, name):
        """A file of the test folder (name may have folders), as bytes."""
        script = "[Convert]::ToBase64String([IO.File]::ReadAllBytes('%s'))" % self.path(name).replace("'", "''")
        return base64.b64decode(self.powershell(script).strip())

    def state_folder(self):
        """
        The folder Blite runs with as LOCALAPPDATA, for its recovery files: a test's own, not the test account's, as a Blite that
        is stopped from outside (a closed connection or window, Ctrl+Break) writes recovery files, which a later test would
        otherwise be asked about.
        """
        return self.path('state')

    def clear_state(self):
        """Removes Blite's recovery files (the state folder)."""
        state = self.state_folder()
        self.ssh('if exist "%s" rmdir /s /q "%s"' % (state, state))

    def stop(self):
        """Stops every Blite of the test account, unsaved changes and all."""
        self.ssh('powershell -NoProfile -Command "Get-Process blite-win-x64 -ErrorAction SilentlyContinue | '
                 'ForEach-Object { $_.Kill(); $_.WaitForExit(5000) | Out-Null }; exit 0"')


class VmConsole(Vm):
    """Blite in a console window on the test account's desktop: keys with key-sender, the screen with console-dump."""

    def __init__(self, host='win11-vm', folder='C:\\BliteTest',
                 blite=os.path.join(REPOSITORY, 'dist', 'blite-win-x64.exe'),
                 dump=os.path.join(REPOSITORY, 'dist', 'tests', 'console-dump-win-x64.exe'),
                 sender=os.path.join(REPOSITORY, 'dist', 'tests', 'key-sender-win-x64.exe')):
        super().__init__(host, folder, blite)
        for tool in (dump, sender):
            if not os.path.exists(tool):
                raise RuntimeError('%s is missing: make windows-tests' % tool)
        self.copy_in({'console-dump-win-x64.exe': open(dump, 'rb').read(),
                      'key-sender-win-x64.exe': open(sender, 'rb').read(),
                      'dump.ps1': DUMP_SCRIPT.replace('\n', '\r\n').encode('ascii'),
                      'keys.ps1': KEYS_SCRIPT.replace('\n', '\r\n').encode('ascii')})
        dump_command = '%s\\console-dump-win-x64.exe --colors %s\\screen.txt' % (folder, folder)
        keys_command = '%s\\key-sender-win-x64.exe %s\\keys.txt' % (folder, folder)
        task = 'schtasks /create /tn %s /tr "%s" /sc once /st 00:00 /sd 01/01/2030 /it /f >nul'
        self.ssh(' && '.join([task % ('BliteConsole', folder + '\\run.cmd'), task % ('BliteDump', dump_command),
                              task % ('BliteKeys', keys_command)]))

    def start(self, files, arguments, options='--no-borders --no-restore --autosave off', keep_state=False):
        """
        Stops any Blite, writes files into the test folder, and starts Blite in a console window there with options and
        arguments (file names, relative to the folder); returns its first screen. Recovery files of the Blite before are removed
        unless keep_state.
        """
        self.stop()
        if not keep_state:
            self.clear_state()
        run = ('@echo off\r\ncd /d %s\r\nset "LOCALAPPDATA=%s"\r\nset "BLITE_FLAGS="\r\n'
               'start "Blite" %s cmd /c "%s%s\\blite-win-x64.exe %s %s & exit 0"\r\n'
               % (self.folder, self.state_folder(), terminal_command(self.folder), code_page_command(), self.folder, options,
                  ' '.join(arguments)))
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

    def keys(self, *names):
        """
        Presses keys one after another: 'down', 'kp+', 'f5', or chords such as 'alt+l', 'ctrl+pgdn', 'altgr+2' (KEYS has the
        names; a letter or digit is the key at its place on a US keyboard).
        """
        chords = []
        for name in names:
            parts = name.split('+') if name not in KEYS else [name]
            if parts[-1] == '' and name.endswith('+'):
                parts = parts[:-2] + [parts[-2] + '+']  # 'alt+kp+'
            codes = [KEYS[part] for part in parts]
            if 'ctrl' in parts and 'pause' in parts:
                codes[parts.index('pause')] = BREAK
            chords.append('+'.join(codes))
        if chords:
            answer = self.ssh('powershell -NoProfile -ExecutionPolicy Bypass -File %s\\keys.ps1 "%s"'
                              % (self.folder, ' '.join(chords))).strip()
            if answer != 'ok':
                raise RuntimeError('key-sender: %s' % answer)

    def type(self, text):
        """
        Types text: letters, digits and spaces on any layout like a US one (QWERTY), and the punctuation in DANISH with the
        VM's Danish layout (layout_is_danish() tells).
        """
        keys = []
        for c in text:
            if c == ' ':
                keys.append('space')
            elif c in DANISH:
                keys.append(DANISH[c])
            elif c.isascii() and c.isalnum():
                keys.append('shift+' + c.lower() if c.isupper() else c)
            else:
                raise ValueError('type() has no key for %r' % c)
        self.keys(*keys)

    def layout_is_danish(self):
        """Whether the key right of L types æ, as on the Danish layout; Blite must be in a buffer, which this leaves as it was."""
        before = self.screen()
        self.keys('semicolon')
        typed = self.screen()
        self.keys('backspace')
        self.screen()
        row = before.cursor[0]
        return typed.rows[row][:before.cursor[1] + 1].endswith('æ')

    def screen(self, settle=True):
        """Reads the screen; with settle, reads again until two readings agree, so that the last key has been handled."""
        screen = self.read_screen()
        for _ in range(10 if settle else 0):
            again = self.read_screen()
            if again == screen:
                break
            screen = again
        return screen

    def wait_screen(self, condition, seconds=30):
        """Reads the screen until condition(screen) holds, for what takes time (the network); returns the last screen read."""
        end = time.time() + seconds
        screen = self.screen()
        while not condition(screen) and time.time() < end:
            time.sleep(0.5)
            screen = self.screen()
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

# Writes the chords into keys.txt, runs key-sender through its task on the desktop and writes its answer ("ok" or "error: ..."),
# once it has pressed the keys and exited, so that the next run of the task isn't refused as one that is still running.
KEYS_SCRIPT = r'''param([string]$chords)
$file = Join-Path $PSScriptRoot 'keys.txt'
$done = "$file.done"
Remove-Item $done -ErrorAction SilentlyContinue
[IO.File]::WriteAllText($file, $chords)
schtasks /run /tn BliteKeys | Out-Null
$end = (Get-Date).AddSeconds(15)
$answer = $null
while ($null -eq $answer) {
    if (Test-Path $done) {
        try { $answer = [IO.File]::ReadAllText($done) } catch { $answer = $null }
    }
    if ($null -eq $answer) {
        if ((Get-Date) -gt $end) {
            $answer = 'error: no answer within 15 seconds'
        } else {
            Start-Sleep -Milliseconds 20
        }
    }
}
while ((Get-Process key-sender-win-x64 -ErrorAction SilentlyContinue) -and (Get-Date) -lt $end) { Start-Sleep -Milliseconds 20 }
Write-Output $answer
'''
