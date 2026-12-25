from harness import *
import os, re, shutil, subprocess

# The help (Alt+H): the menus, the pages of the manual, links, key-specific help and --check-manual.
d='/tmp/t_help'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
open(d+'/a.c', 'w').write('int main(void)\n{\n    return 0;\n}\n')
BLITE = os.environ.get('BL_BIN', 'blite')

def start(cols=80, rows=25):
    global e
    e = Ed(['--no-restore', 'a.c'], cwd=d, cols=cols, rows=rows)
def title():
    """The popup's title, from its top frame line."""
    for line in e.screen.display:
        if '\u2554' in line:
            return line.split('\u2554')[1].split('\u2557')[0].strip('\u2550 ')
    return None
def inside():
    """The lines inside the popup's frame, without the blanks at their ends."""
    return [l.split('\u2551')[1].strip() for l in e.screen.display if l.count('\u2551') >= 2]
def report(label):
    lines = inside()
    print(label + ':', repr(title()), len(lines), 'lines')
    for line in lines:
        if line:
            print('   ', line)
    print('    status:', e.status().strip())

# 1. The help menu: the pages of the front page, with key-specific help third, as in BRIEF; a letter selects.
start()
e.send(alt('h')); report('1 menu')
e.send('m', 'enter'); report('1 M opens')
e.send('esc'); print('1 Esc in a page menu:', repr(title()))
e.send('esc'); print('1 Esc in the help menu:', repr(title()), repr(e.line(1)))

# 2. A section, and a page without sections, which opens at once; the long one scrolls, with arrows on the frame.
e.send(alt('h'), 'm', 'enter', 'enter'); report('2 first section')
e.send('esc'); e.send(alt('h'), 'down', 'enter'); print('2 quick reference:', repr(title()), inside()[:3])
frame = [l for l in e.screen.display if '\u2551' in l or '\u2554' in l or '\u255a' in l]
print('2 more below:', '\u25bc' in frame[-1], 'more above:', '\u25b2' in frame[0])
e.send('pgdn', 'pgdn'); frame = [l for l in e.screen.display if '\u2554' in l or '\u255a' in l]
print('2 after PgDn PgDn:', inside()[0], '| above:', '\u25b2' in frame[0])
e.send('end'); print('2 End:', inside()[-3:]); e.send('home'); print('2 Home:', inside()[0])

# 3. Links: Tab selects one (in the selection's color), Enter follows it, Backspace goes back, and again to the menu.
e.send('kp-')
print('3 Keypad minus:', repr(title()))
e.send('m', 'enter', 'down', 'down', 'down', 'enter'); print('3 section:', repr(title()))
e.send('tab')
row = [i for i, l in enumerate(e.screen.display) if 'Editing' in l and '\u2551' in l][0]
column = e.screen.display[row].index('Editing')
cells = e.screen.buffer[row]
print('3 link selected:', cells[column].bg != cells[column - 3].bg, '| status:', e.status().strip())
e.send('enter'); report('3 followed')
e.send('bksp'); print('3 back:', repr(title()))
e.send('bksp'); print('3 back again:', repr(title()))
e.send('esc', 'esc')

# 4. Key-specific help: the section that names the key, with its keys in the bottom border; Alt+H there does nothing; a key
#    without help says so.
e.send(alt('h'), 'down', 'down', 'enter'); print('4 asks:', e.status().strip())
e.send('\x1b[1;3C'); print('4 Alt+Right:', repr(title()))
print('4 keys:', [l.strip(' #a-z') for l in e.screen.display if '\u255a' in l])
e.send(alt('h')); print('4 Alt+H there:', repr(title()))
e.send('esc')
e.send(alt('h'), 'down', 'down', 'enter', '\x1b[1;3A'); print('4 Alt+Up:', e.status().strip())
e.send('esc'); print('4 Esc:', repr(title()))
e.send('esc'); e.send(alt('h'), 'down', 'down', 'enter', alt('h')); print('4 Alt+H:', repr(title()))
e.send('esc')
print('4 after the help:', repr(e.line(1)), e.cursor())
e.close()

# 5. A narrow screen wraps the text to its width and cuts a keys line short; one too small says so.
start(cols=44, rows=20)
e.send(alt('h'), 'm', 'enter', 'down', 'down', 'down', 'down', 'enter'); report('5 narrow')
e.send('kp-', 'down', 'down', 'enter'); print('5 cut short:', [l.strip(' #a-z') for l in e.screen.display if '\u255a' in l])
e.send('esc'); e.close()
start(cols=26, rows=7)
e.send(alt('h'), 'enter'); print('5 too small:', e.status().strip()); e.close()

# 6. The home page is in "Help on help".
start()
e.send(alt('h'), 'enter', 'end'); print('6 home page:', [l for l in inside() if 'Home page' in l or 'github' in l]); e.close()

# 6b. Code between fences keeps its lines: the sample [settings] file shows a setting a line, not run together as a paragraph.
def choose(name):
    items = [l.strip() for l in inside()]
    e.send(*['down'] * items.index(name), 'enter')
start(rows=40)
e.send(alt('h')); choose('Settings and sessions'); choose('Settings')
print('6b code:', [l for l in inside() if l.lstrip().startswith(('[settings]', 'tab_width', 'use_tabs'))])
e.close()

# 7. --check-manual: every key is described and nothing else is wrong, so the exit status is 0.
r = subprocess.run([BLITE, '--check-manual'], capture_output=True, text=True)
lines = r.stdout.splitlines()
print('7 exit', r.returncode, '|', lines[-1], '| other than keys:', [l for l in lines[:-1] if 'names this key' not in l])
print('ok help')
