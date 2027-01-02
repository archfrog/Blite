from harness import *
import os, re, shutil, subprocess

# The help (Alt+H): the menus, the pages of the manual, links, key-specific help and --check-manual.
d = suite_folder(); os.makedirs(d)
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
def keys():
    """The Keys popup that Alt+H shows over a popup: its lines, as "key  action"."""
    rows = [l for l in e.screen.display if '\u2554' in l and 'Keys' in l]
    if not rows: return None
    top = e.screen.display.index(rows[0]); left = rows[0].rfind('\u2554', 0, rows[0].index('Keys'))
    right = rows[0].index('\u2557', left)
    shown = []
    for line in e.screen.display[top + 1:]:
        if line[left] == '\u255a': shown.append(line[left:right + 1].strip('\u255a\u255d\u2550 ')); break
        if line[left + 1:right].strip(): shown.append(' '.join(line[left + 1:right].split()))
    return shown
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
e.send('esc'); print('2 Esc, the page menu again:', repr(title()))
e.send('esc', 'esc'); e.send(alt('h'), 'down', 'enter'); print('2 quick reference:', repr(title()), inside()[:3])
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

# 4. Key-specific help: the section that names the key, with its keys in the bottom border; Alt+H there shows the page's keys, as
#    in every popup (keys()); a key without help says so.
e.send(alt('h'), 'down', 'down', 'enter'); print('4 asks:', e.status().strip())
e.send('\x1b[1;3C'); print('4 Alt+Right:', repr(title()))
print('4 keys:', [l.strip(' #a-z') for l in e.screen.display if '\u255a' in l])
e.send(alt('h')); print('4 Alt+H there:', keys()); e.send('esc'); print('4 Esc, the page again:', repr(title()))
e.send('esc'); print('4 Esc on the page asks again, as BRIEF:', e.status().strip(), '|', repr(title()))
e.send('\x1b[1;3A'); print('4 Alt+Up:', e.status().strip())
e.send('esc'); print('4 Esc:', repr(title()))
e.send('esc'); e.send(alt('h'), 'down', 'down', 'enter', alt('h')); print('4 Alt+H:', repr(title()))
e.send('kp-'); print('4 Keypad minus on the page:', repr(title()))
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

# 6c. Alt+H in every popup shows its keys, from the same hint as the status line or the frame; Enter or Esc closes them, and the
#     popup below is back. The buffer list, Go to routine, a Tab list, the help's menus, and an error popup.
import stat
start(rows=30)
for label, keys_before in [('buffer list', [alt('b')]), ('routines', [ctrl('g')]), ('Tab list', ['f10', 'tab']),
                           ('help menu', [alt('h')])]:
    e.send(*keys_before); e.send(alt('h')); shown = keys(); e.send('enter')
    e.wait_screen(lambda ed: keys() is None, 'the Keys popup to close'); back = title() is not None
    print('6c', label + ':', shown, '| closed, the popup is back:', back); e.send('esc', 'esc')
e.close()
locked = d + '/locked'; os.makedirs(locked, exist_ok=True); open(locked + '/f.txt', 'w').write('one\n')
e = Ed(['--no-restore', '--no-backups', 'locked/f.txt'], cwd=d, cols=80, rows=20)
os.chmod(locked + '/f.txt', 0o444); os.chmod(locked, 0o555); e.type('x'); e.send(alt('w'))
e.send(alt('h')); print('6c error popup:', keys()); e.send('esc')
e.wait_screen(lambda ed: keys() is None, 'the Keys popup to close'); print('6c error popup still there:', title())
e.send('esc'); e.close(); os.chmod(locked, 0o755); os.chmod(locked + '/f.txt', 0o644)

# 6d. A table or code wider than the text widens the popup on a wide screen, up to the screen less two columns on each side; the
# paragraphs stay wrapped as on 80 columns. "Go to a line or a routine" has a table of examples.
for cols in (160, 100):
    e = Ed(['--no-restore'], cols=cols, rows=50)
    e.send(alt('h'), 'm', 'enter', 'g', 'enter')
    rows = [l for l in e.screen.display if '\u2551' in l]
    left, right = rows[0].index('\u2551'), rows[0].rindex('\u2551')
    text = [l[left + 2:right].rstrip() for l in rows]
    row = [l for l in text if l.startswith('public static async')]
    widest_paragraph = max(len(l) for l in text if l and not l.startswith(('In the file', '\u2500')) and '  ' not in l.strip())
    print('6d', cols, 'columns: frame', right - left + 1, 'wide at', left, '| the row:', row,
          '| widest paragraph line', widest_paragraph)
    e.send('esc', 'esc', 'esc'); e.close()

# 7. --check-manual: every key is described and nothing else is wrong, so the exit status is 0.
r = subprocess.run([BLITE, '--check-manual'], capture_output=True, text=True)
lines = r.stdout.splitlines()
print('7 exit', r.returncode, '|', lines[-1], '| other than keys:', [l for l in lines[:-1] if 'names this key' not in l])
print('ok help')
