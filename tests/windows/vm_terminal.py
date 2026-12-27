"""
Runs Blite in the Windows VM over SSH, in Windows' pseudo-console (ConPTY), driven by tests/harness.py's Ed as the suites drive it
on Linux: send() keys, read screen.display (CONTRIBUTING.md, "Testing on Windows in a virtual machine"). Faster than a console
window (vm_console.py), but ConPTY doesn't pass on the keypad's + - * or xterm's Ctrl+Enter; for Windows' paths, files and
the rest of Blite on Windows.

    from vm_terminal import VmTerminal
    vm = VmTerminal()
    vm.copy_in({'a.txt': 'one\\r\\n'}, 'paths')
    e = vm.ed(['a.txt'], cwd='paths')
    e.send(alt('e'))
    ...
    e.close()

Blite runs with its own LOCALAPPDATA (recovery files), emptied at every start: closing the connection closes Blite's console,
and Blite then writes recovery files for its modified buffers, which a later test would otherwise be asked about.
"""
import os
import sys

FOLDER = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, FOLDER)
sys.path.insert(0, os.path.dirname(FOLDER))
import harness  # noqa: E402
from vm_console import Vm, code_page_command  # noqa: E402

# ConPTY and the network come between Blite and the harness: give each key longer for its first output and its quiet.
os.environ.setdefault('BL_WAIT', '0.3')
os.environ.setdefault('BL_QUIET', '0.1')
harness.Ed.WAIT = float(os.environ['BL_WAIT'])
harness.Ed.QUIET = float(os.environ['BL_QUIET'])


class VmTerminal(Vm):
    def ed(self, args, cwd='', cols=100, rows=30, options='--no-borders --no-restore --autosave off', environment=None):
        """
        Starts Blite in the VM in the folder cwd of the test folder, with options and args (Windows paths, relative to cwd, or
        absolute) and the environment variables environment adds; returns the harness's Ed for it, its first screen drawn.
        """
        self.stop()
        self.clear_state()
        variables = dict({'LOCALAPPDATA': self.state_folder(), 'BLITE_FLAGS': ''}, **(environment or {}))
        # No space before "&&": under ssh -tt, cmd keeps the one after the closing quote in the value (USERPROFILE "C:\home ").
        settings = ''.join('set "%s=%s"&& ' % (name, value) for name, value in variables.items())
        blite = '"%s" %s %s' % (self.path('blite-win-x64.exe'), options, ' '.join(quoted(arg) for arg in args))
        command = 'cd /d "%s" && %s%s%s' % (self.path(cwd), settings, code_page_command(), blite)
        saved = os.environ.get('BL_BIN')
        os.environ['BL_BIN'] = 'ssh'
        try:
            return harness.Ed(['-tt', '-o', 'LogLevel=ERROR', '-o', 'BatchMode=yes', self.host, command], cols=cols, rows=rows,
                              options='')
        finally:
            if saved is None:
                del os.environ['BL_BIN']
            else:
                os.environ['BL_BIN'] = saved


def quoted(argument):
    """An argument for cmd's command line: in quotes if it has a space."""
    return '"%s"' % argument if ' ' in argument else argument
