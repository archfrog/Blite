"""
Runs every test of the Windows VM (the files vm_*.py here but the modules vm_console.py and vm_terminal.py, and this one), one
after another, as they share the VM's desktop, with Windows' code page and with UTF-8 (chcp 65001), the keyboard tests also in
Windows Terminal (VM_TERMINAL=wt; Windows 11's default terminal, whose keys reach Blite through ConPTY), and sums them up
(CONTRIBUTING.md, "Testing on Windows in a virtual machine"). `make vm-tests` builds what they need and runs this. Exits with 0 if
all passed, 1 if any failed, and 2 if the VM can't be reached.

    python3 tests/windows/vm_tests.py [NAME ...]     # NAME: keypad, altgr, ... (all without one)
"""
import glob
import os
import subprocess
import sys
import time

FOLDER = os.path.dirname(os.path.abspath(__file__))
NOT_TESTS = {'vm_console.py', 'vm_terminal.py', 'vm_tests.py'}
# Every test runs with the console's code page as Windows sets it, and with UTF-8 (chcp 65001), which Blite must work with too.
CODE_PAGES = ['', '65001']
# The tests of keys that also run in Windows Terminal; the others use the console window's system menu (Alt+Space), or SSH.
WINDOWS_TERMINAL_TESTS = {'vm_altgr.py', 'vm_alt_keys.py', 'vm_keypad.py'}


def reachable():
    """Whether the VM runs and answers over SSH; says what's wrong if not."""
    state = subprocess.run(['virsh', '-q', '-c', 'qemu:///system', 'domstate', 'win11'], capture_output=True, text=True)
    if state.returncode != 0 or state.stdout.strip() != 'running':
        found = state.stdout.strip() or state.stderr.strip()
        print('The VM win11 is not running (%s): virsh -c qemu:///system start win11' % found)
        return False
    answer = subprocess.run(['ssh', '-o', 'LogLevel=ERROR', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=10', 'win11-vm',
                             'echo %USERNAME%'], capture_output=True, text=True)
    if answer.returncode != 0:
        print('ssh win11-vm fails: %s' % (answer.stderr.strip() or answer.stdout.strip()))
        return False
    return True


def main(names):
    tests = sorted(path for path in glob.glob(os.path.join(FOLDER, 'vm_*.py')) if os.path.basename(path) not in NOT_TESTS)
    if names:
        wanted = {'vm_%s.py' % name for name in names}
        unknown = wanted - {os.path.basename(path) for path in tests}
        if unknown:
            print('No such test: %s' % ', '.join(sorted(unknown)))
            return 2
        tests = [path for path in tests if os.path.basename(path) in wanted]
    if not reachable():
        return 2
    failed = []
    runs = 0
    for terminal in ['conhost', 'wt']:
        for code_page in CODE_PAGES:
            environment = dict(os.environ, VM_CODE_PAGE=code_page, VM_TERMINAL=terminal)
            for path in tests:
                if terminal == 'wt' and os.path.basename(path) not in WINDOWS_TERMINAL_TESTS:
                    continue
                name = '%s, code page %s' % (os.path.basename(path), code_page or 'Windows\' default')
                if terminal == 'wt':
                    name += ', Windows Terminal'
                print('== %s' % name, flush=True)
                start = time.time()
                status = subprocess.run([sys.executable, path], env=environment).returncode
                result = 'ok' if status == 0 else 'FAILED, exit %d' % status
                print('== %s: %s (%.0f s)\n' % (name, result, time.time() - start), flush=True)
                runs += 1
                if status != 0:
                    failed.append(name)
    if failed:
        print('%d of %d failed: %s' % (len(failed), runs, '; '.join(failed)))
        return 1
    print('all %d ok' % runs)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
