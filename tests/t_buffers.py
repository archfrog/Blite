from harness import *
import os, re, shutil

# Deleting buffers, and read-only buffers.
d = suite_folder(); os.makedirs(d)

# Deleting buffers: one that is shown is replaced by the next in the buffer list (round to the first), the last one by an empty
# buffer without a file; a modified one is asked about, where the D of a held key is no answer.
for n in ('1', '2', '3', '4'):
    open(d+'/b'+n,'w').write('file '+n+'\n')
def buffers():
    """The names in the open buffer list."""
    return [m.group(1) for line in e.screen.display for m in [re.search(r'\d\) [ *](\[No file\]|\S+) ', line)] if m]
def title_of(row=0): return e.screen.display[row].strip('═─ ')
e = Ed(['--no-backups','b1','b2','b3','b4'], cwd=d)
e.send(alt('n'), alt('n'), alt('b')); assert buffers() == ['b3', 'b1', 'b2', 'b4'], buffers()  # the current one first
e.send(alt('d')); assert buffers() == ['b1', 'b2', 'b4'], buffers()  # the shown one: the next row is shown
e.send('end', 'del'); assert buffers() == ['b1', 'b2'], buffers()  # the last row, not shown; Del as Alt+D
e.send('home', alt('d'), alt('d'), 'kp-', 'kp-'); assert buffers() == ['[No file]'], buffers()  # a held key; keypad minus
e.send('esc'); assert title_of() == '' and e.line(1) == '', (title_of(), e.line(1))
e.send('cminus'); assert 'No buffer to delete' in e.status(), e.status()
e.type('x'); assert title_of() == '*' and e.line(1) == 'x', title_of()  # the empty buffer is usable
e.send('cminus', 'n'); assert e.line(1) == 'x', e.line(1)
e.send('cminus', 'y'); assert title_of() == '' and e.line(1) == '', title_of()
e.close()
e = Ed(['--no-backups','b1','b2','b3'], cwd=d)
e.type('changed '); e.send(alt('b'), alt('d'), alt('d'), alt('d'))  # modified: asked about, however long Alt+D is held
assert 'has not been saved' in e.status(), e.status()
e.send('n'); assert buffers() == ['b1', 'b2', 'b3'], buffers()
e.send(alt('d'), 'y'); assert buffers() == ['b2', 'b3'], buffers()
e.send('esc'); assert title_of() == d+'/b2', title_of()
e.send(alt('n'), 'cminus'); assert title_of() == d+'/b2', title_of()  # Ctrl+Minus: round to the first
e.send('cminus'); assert title_of() == '' and 'Buffer deleted' in e.status(), (title_of(), e.status())  # the last one
e.close()
assert open(d+'/b1').read() == 'file 1\n'
e = Ed(['--no-backups','b1','b2','b3'], cwd=d)  # two windows: deleting the other window's buffer leaves the current one alone
e.send('f3', 'down', alt('n'))
rows = [i for i, line in enumerate(e.screen.display) if '═══' in line or '───' in line]
assert [title_of(i) for i in rows] == [d+'/b1', d+'/b2'], [title_of(i) for i in rows]
e.send(alt('b')); assert buffers() == ['b2', 'b1', 'b3'], buffers()
e.send('down', alt('d'), 'esc')
assert [title_of(i) for i in rows] == [d+'/b3', d+'/b2'], [title_of(i) for i in rows]
e.send(alt('b'), alt('d'), alt('d'), alt('d'), 'esc')  # both windows end up with the empty buffer
assert [title_of(i) for i in rows] == ['', ''], [title_of(i) for i in rows]
e.send(alt('x')); assert e.wait_exit()
# Typing filters the list: only the buffers whose name holds the text, anywhere and ignoring case, are left, with their numbers
# in the whole list; the text is shown in the bottom of the frame and marked in the names. "-" is typed into the filter too, and
# keypad minus deletes. Once a "/" is typed, the paths are searched. A text nothing holds leaves the list empty: the commands do
# nothing then, and Backspace brings the buffers back. While something is typed, the title says so too ("Buffer List (filter: a)"),
# so that a short list isn't taken for one that lost buffers, and the hint has Bksp=unfilter for typing=filter; the Keys popup
# spells it out as Backspace.
for name in ('apple.txt', 'avocado.txt', 'Banana.txt', 'deleted.txt', 'my-notes.txt'):
    open(d+'/'+name, 'w').write(name + '\n')
def selected():
    """The names on rows whose background is not the popup's (its frame's): the selection."""
    top = next(y for y, line in enumerate(e.screen.display) if '╔' in line)
    popup = e.screen.buffer[top][e.screen.display[top].index('╔')].bg
    return [m.group(1) for y, line in enumerate(e.screen.display) for m in [re.search(r'\d\) [ *](\S+) ', line)]
            if m and e.screen.buffer[y][m.start()].bg != popup]
def numbered():
    return [m.group(1) + ' ' + m.group(2) for line in e.screen.display for m in [re.search(r'(\d+)\) [ *](\S+) ', line)] if m]
def frame_bottom(): return next(l for l in e.screen.display if '╚' in l).strip(' ═╚╝')
def frame_top(): return next(l for l in e.screen.display if '╔' in l).strip(' ═╔╗')
e = Ed(['--colors', '256', '--no-backups', 'apple.txt', 'avocado.txt', 'Banana.txt', 'deleted.txt', 'my-notes.txt'], cwd=d)
e.send(alt('b')); print('title:', frame_top())
e.type('a'); print('a:', numbered(), '| frame:', frame_bottom(), '| selected:', selected(), '| title:', frame_top())
print('  hint:', e.screen.display[-1].strip())
e.send(alt('h')); print('  Alt+H, Keys popup (Bksp spelled out):', [m for l in e.screen.display if '║' in l
                                                                      for m in re.findall(r'(\S+) +unfilter', l)]); e.send('esc')
row = next(y for y, l in enumerate(e.screen.display) if 'Banana.txt' in l); x = e.screen.display[row].index('Banana.txt')
print('  marked in Banana.txt:', ''.join('#' if e.screen.buffer[row][x + i].bg == 'ffd700' else '.' for i in range(10)))
e.type('N'); print('aN:', numbered(), '| frame:', frame_bottom())
e.send('bksp'); e.type('V'); print('aV:', numbered())
e.send('bksp', 'bksp'); print('all back:', numbered(), '| frame:', repr(frame_bottom()), '| title:', frame_top())
print('  hint:', e.screen.display[-1].strip())
e.type('-'); print('-:', numbered())
e.send('bksp'); e.type('t_buffers/'); print('t_buffers/ (the paths):', numbered())
e.send(*['bksp'] * len('t_buffers/')); e.type('zz'); print('zz:', numbered(), '| frame:', frame_bottom())
e.send('enter', alt('d'), 'kp-', alt('w'))
print('  the commands do nothing:', numbered(), '| still open:', 'zz' in frame_bottom())
e.send('bksp', 'bksp'); e.type('a'); e.send('down'); print('a, Down:', selected())
e.send('kp-'); print('keypad minus deleted it:', numbered(), '| selected:', selected())
e.send('enter'); assert title_of() == d+'/Banana.txt', title_of()
e.send(alt('b')); e.type('APP'); e.send(alt('e')); assert title_of() == d+'/apple.txt', title_of()
e.close()
print("ok deleting buffers")

# Read-only buffers: no command changes the text, the modified flag or the file; moving, marking, copying and searching work.
text = 'alpha beta\n\tgamma delta\nepsilon\n'
open(d+'/ro.txt','w').write(text); open(d+'/rw.txt','w').write('other\n')
e = Ed(['--no-backups','--readonly','ro.txt','new.txt'], cwd=d)
def field(): return re.search(r' (RO|RW)\b', e.screen.display[-1]).group(1)
def unchanged(what):
    assert [e.line(i) for i in (1, 2, 3)] == ['alpha beta', '        gamma delta', 'epsilon'], (what, e.screen.display[1:5])
    assert title_of() == d+'/ro.txt', (what, title_of())
assert field() == 'RO', e.screen.display[-1]
e.send('kp+')  # copying is allowed, and fills the scrap for the paste below
for what, keys in {'typing': ['x'], 'enter': ['enter'], 'split': [ctrl('m')], 'tab': ['tab'], 'backspace': ['right', 'bksp'],
                   'delete': ['del'], 'line': [alt('d')], 'to end': [alt('k')], 'to start': [ctrl('k')], 'word': [K['abksp']],
                   'quote': [alt('q')], 'paste': ['ins'], 'cut': ['kp-'],
                   'pasted text': ['\x1b[200~pasted\x1b[201~'], 'translate': [alt('t')], 'read file': [alt('r')],
                   'save': [alt('w')]}.items():
    e.send('cpgup'); e.send(*keys)
    assert 'Buffer is read-only.' in e.screen.display[-1], (what, e.screen.display[-1]); unchanged(what)
for what, keys in {'block delete': ['del'], 'block cut': ['kp-'], 'indent': ['tab'], 'outdent': ['stab']}.items():
    e.send('cpgup', alt('l'), 'down', *keys)
    assert 'Buffer is read-only.' in e.screen.display[-1], (what, e.screen.display[-1]); unchanged(what)
    e.send(alt('l'))
for command in ('toupper', 'line_ending crlf', 'crlf on'):
    e.send('cpgup', 'f10'); e.type(command + '\r')
    assert 'Buffer is read-only.' in e.screen.display[-1] and '  LF  ' in e.screen.display[-1], (command, e.screen.display[-1])
    unchanged(command)
e.send('cpgup', 'f5'); e.type('gamma\r'); assert e.cursor()[0] == 2, e.cursor()  # searching works
e.send(alt('n')); assert field() == 'RW', e.screen.display[-1]  # a file that does not exist yet is to be written
e.send(alt('n'), 'cpgup', 'f10'); e.type('read_only off\r'); assert field() == 'RW', e.screen.display[-1]
e.type('x'); assert e.line(1) == 'xalpha beta', e.line(1)
e.send('f10'); e.type('read_only on\r'); assert field() == 'RW' and 'Save the buffer' in e.status(), e.status()
e.send(alt('w'), 'f10'); e.type('read_only\r'); assert field() == 'RO', e.screen.display[-1]
e.close()
assert open(d+'/ro.txt').read() == 'x' + text
os.chmod(d+'/ro.txt', 0o444)
e = Ed(['--no-backups','ro.txt','rw.txt'], cwd=d); assert field() == 'RO', e.screen.display[-1]  # the file itself
e.send(alt('n')); assert field() == 'RW', e.screen.display[-1]
e.close(); os.chmod(d+'/ro.txt', 0o644)
# Alt+O gives a read-only buffer a file of its own, which it may change and save; the read-only file stays as it was. The same
# for a file that is read-only on disk.
for how, args in (('-r', ['-r']), ('on disk', [])):
    copy = d + '/copy.txt'
    if os.path.exists(copy): os.remove(copy)
    if not args: os.chmod(d+'/ro.txt', 0o444)
    e = Ed(['--no-backups', '--no-restore'] + args + ['ro.txt'], cwd=d); before = open(d+'/ro.txt').read()
    e.send(alt('o'), *['bksp'] * 6); e.type('copy.txt'); e.send('enter')
    message = re.sub(r'\s{3,}.*$', '', e.status().strip())
    print('Alt+O, read-only ' + how + ':', message, '|', field(), '|', title_of().replace(d, 'D'))
    e.type('new '); e.send(alt('w')); e.wait_written(); e.close(); os.chmod(d+'/ro.txt', 0o644)
    print('  copy.txt:', repr(open(copy).read()[:15]), '| ro.txt unchanged:', open(d+'/ro.txt').read() == before)
# -r makes the files named after it read-only, until -w (--writable, --no-readonly); a wildcard's files get the state of its
# place, -r in BLITE_FLAGS comes before every file, a new file stays writable, and -w doesn't make a file writable that can't be
# written.
for name in 'p.txt', 'q.txt', 's.md', 't.md', 'locked.txt': open(d + '/' + name, 'w').write(name + '\n')
os.chmod(d + '/locked.txt', 0o444)
def access(args, flags=''):
    global e
    e = Ed(['--no-backups', '--no-restore'] + args, cwd=d, cols=130, env={'BLITE_FLAGS': flags}); states = []
    for _ in range(len(args) + 3):  # more than the buffers: Alt+N comes round again
        states.append(title_of().replace(d + '/', '') + ' ' + re.search(r' (RO|RW)\b', e.screen.display[-1]).group(1))
        e.send(alt('n'))
    e.close(); return sorted(set(states))
for args, flags in ((['p.txt', '-r', 'q.txt'], ''), (['-r', 'p.txt', '-w', 'q.txt'], ''), (['-r', 'p.txt', '--no-readonly', 'q.txt'], ''),
                    (['-r', 'p.txt', '--writable', 'q.txt'], ''), (['p.txt', 'q.txt'], '-r --writable'),
                    (['--readonly', '*.md', '-w', 'p.txt'], ''), (['p.txt', 'q.txt'], '-r'), (['-w', 'p.txt', 'q.txt'], '-r'),
                    (['-r', 'new.txt', 'p.txt'], ''), (['-w', 'locked.txt'], ''), (['-r', '--', 'p.txt', '-w'], '')):
    print('-r/-w', ' '.join(args), '| BLITE_FLAGS=' + flags if flags else '', '->', access(args, flags))
# -w on a file that can't be written says so; without -w, such a file just opens read-only, as always.
for args in ['-w', 'locked.txt'], ['locked.txt'], ['-r', 'locked.txt']:
    e = Ed(['--no-backups', '--no-restore'] + args, cwd=d); print('message', ' '.join(args), '->', repr(without_version(e.status().split('   ')[0].strip()))); e.close()
os.chmod(d + '/locked.txt', 0o644)
print("ok read-only buffers")

# Alt+O: a new name changes the output file; the name the question shows, left as it is, ends the command without a message.
def message(): return re.sub(r'\s{3,}.*$', '', e.status().strip())
open(d + '/o.txt', 'w').write('text\n'); open(d + '/taken.txt', 'w').write('x\n')
e = Ed(['--no-backups', '--no-restore', 'o.txt'], cwd=d)
e.send(alt('o')); print('Alt+O asks:', message()); e.send('enter'); print('unchanged name:', repr(message()), title_of())
e.send(alt('o'), *['bksp'] * 5); e.type('taken.txt'); e.send('enter'); print('a file that exists:', message())
e.send(alt('o'), *['bksp'] * 5); e.type('new.txt'); e.send('enter'); print('new name:', message(), title_of()); e.close()

# A file in the home folder is shown with "~" for it: in the window title, the buffer list and Alt+F; others with their full path.
home = d + '/home'; os.makedirs(home + '/notes', exist_ok=True)
open(home + '/notes/todo.txt', 'w').write('todo\n'); open(d + '/outside.txt', 'w').write('out\n')
e = Ed(['--no-backups', '--no-restore', 'home/notes/todo.txt', 'outside.txt'], cwd=d, env={'HOME': home}, cols=80, rows=10)
print('title in the home folder:', title_of(), '| outside:', end=' '); e.send(alt('n')); print(title_of().replace(d, 'D'))
e.send(alt('b')); print('buffer list:', [l.strip(' ║').replace(d, 'D') for l in e.screen.display if ') ' in l]); e.send('esc')
e.send(alt('n'), alt('f')); print('Alt+F:', re.sub(r'\s{3,}.*$', '', e.status().strip())[:30])
e.send('x'); print('modified:', title_of()); e.close()

# A file in a folder that doesn't exist opens no buffer, as BRIEF refused it ("Invalid path specification."): an error popup says
# so, with the names as given, at the start and at Alt+E; a folder that is a file too. Files beside it still open; the start
# without any gives the empty buffer. A file that doesn't exist in a folder that does is still a new file.
def error_popup():
    return ' '.join(l.strip('║ ') for l in e.screen.display if l.count('\u2551') == 2 and l.strip('║ '))
open(d + '/plain.txt', 'w').write('plain\n')
e = Ed(['--no-restore', 'plain.txt', 'nosuch/a.txt', 'brand_new.txt'], cwd=d, cols=80, rows=12)
print('missing folder at the start:', error_popup())
e.send('enter'); e.send(alt('b')); print('its buffers:', buffers()); e.send('esc')
e.send(alt('e')); e.type('plain.txt/b.txt\r'); print('at Alt+E, a file as the folder:', error_popup())
e.send('esc'); print('after Esc:', title_of().replace(d, 'D'), '| buffers:', end=' '); e.send(alt('b')); print(buffers()); e.send('esc')
e.close()
e = Ed(['--no-restore', 'nosuch/a.txt'], cwd=d, cols=80, rows=12)
e.send('esc'); print('only a missing one: an empty buffer:', repr(title_of()), e.line(1) == '', '| status:', e.status().strip()[:20])
e.close()

# Wildcards, expanded by Blite itself (the harness starts it without a shell), on the command line and at Alt+E: ? and character
# sets ([a-c], [!a-c], [^a-c]; an unclosed [ is itself), ** for any number of folders (the top one too) and as the last part for
# every file below, a wildcard in a folder's name, names that mean something in a regular expression, and hidden names, which only
# a pattern starting with "." matches and which ** doesn't enter. The files open in sorted order, the first one shown.
w = d + '/wild'; shutil.rmtree(w, ignore_errors=True)
for name in ('a1.txt', 'b1.txt', 'c1.txt', 'd1.txt', 'ab.txt', 'a+b.txt', '[x.txt', '.hidden.txt', 'top.h',
             'src/one.h', 'src/one.c', 'src/deep/two.h', 'src/.secret/three.h', 'Alpha/x.txt', 'Beta/x.txt', 'Another/y.txt'):
    os.makedirs(os.path.dirname(w + '/' + name), exist_ok=True); open(w + '/' + name, 'w').write(name + '\n')
def opened():
    """The shown file (the window's title), then the open buffers' paths below the test folder, in the buffer list's order: the
    list shows each one's name and then its folder."""
    e.send(alt('b')); rows = []
    for line in e.screen.display:
        row = re.search(r'\d\) [ *](\S+) +' + re.escape(w) + r'(/\S+)? *║', line)
        title = re.search(re.escape(w) + r'/(\S+)', line)
        if row:
            rows.append((row.group(2)[1:] + '/' if row.group(2) else '') + row.group(1))
        elif title:
            rows.append(title.group(1))
    e.send('esc'); return rows
for pattern in ('?1.txt', '[a-c]1.txt', '[!a-c]1.txt', '[^a-c]1.txt', 'a?.txt', '[x.txt', 'a+b.txt', '*.txt', '.*.txt',
                'src/**/*.h', '**/*.h', 'src/**', 'A*/x.txt', '*/x.txt', 'nothing*.txt'):
    e = Ed(['--no-restore', pattern], cwd=w, cols=100, rows=40)
    print('wildcard', pattern + ':', opened(), '|', e.status().strip()[:40] if 'match' in e.status() else '')
    e.close()
e = Ed(['--no-restore', 'top.h'], cwd=w, cols=100, rows=40)
e.send(alt('e')); e.type('src/**/*.h\r'); print('wildcard at Alt+E, src/**/*.h:', opened(), '| shown:', title_of().replace(w, 'W'))
e.send(alt('e')); e.type('zz*\r'); print('wildcard at Alt+E, no match:', e.status().strip()[:30])
e.close()

# Long paths are shortened as the window title's are (file_names_shorten: "…" for folders in the middle), so that their ends,
# which tell files apart, stay in sight: in the buffer list's folders, which mark the typed text where it is shown (in the name
# and the folder, as it is searched for in the whole path; "…" for a part left out), and in the status line's messages that show a path (Alt+F, F10 cd, Alt+R, "already exists"), which then fit the line.
deep = d + '/long/' + '/'.join('folder_number_%d_of_a_deep_tree' % i for i in range(1, 5))
for side in ('left_side', 'right_side'):
    os.makedirs(deep + '/' + side); open(deep + '/' + side + '/same.txt', 'w').write(side + '\n')
def shown_end(text):
    """What follows the "…" (the part of the test's folder kept is the same on every machine), or the text if it has none."""
    return text.split('…', 1)[1] if '…' in text else text
def list_rows():
    return [line.strip(' ║') for line in e.screen.display if ') ' in line and '║' in line]
e = Ed(['--colors', '256', '--no-restore', deep + '/left_side/same.txt', deep + '/right_side/same.txt'], cwd=d, cols=70, rows=12)
e.send(alt('b'))
rows = list_rows()
print('deep folders in the buffer list:', [shown_end(row) for row in rows], '| fit:', all(r.endswith('_side') for r in rows))
def marks(row, x, count): return ''.join('#' if e.screen.buffer[row][x + i].bg == 'ffd700' else '.' for i in range(count))
e.type('ide/sa')  # the folder's end and the name's start; the selected row is never marked, so the second one is looked at
row = [y for y, line in enumerate(e.screen.display) if ') ' in line and '║' in line][1]
line = e.screen.display[row]; folder_end = line.rindex('_side') + len('_side')
print('  typed ide/sa: in the folder', marks(row, folder_end - 4, 5), '| in the name', marks(row, line.index('same.txt'), 4),
      '| rows:', len(list_rows()))
for _ in 'ide/sa':
    e.send('bksp')
e.type('/long/')  # in the part left out: marked on the "…"
row = [y for y, line in enumerate(e.screen.display) if ') ' in line and '║' in line][1]
x = e.screen.display[row].index('…', e.screen.display[row].index(') '))
print('  typed /long/, left out: the … marked:', e.screen.buffer[row][x].bg == 'ffd700', '| rows:', len(list_rows()))
e.send('esc')
e.send(alt('f')); e.wait_status('File:')
message = re.split(r'\s{3,}', e.status().strip())[0]
print('Alt+F:', shown_end(message), '| fits:', message.endswith(')') and len(message) <= 68)
e.send('f10'); e.type('cd ' + deep + '/right_side\r')
message = e.status().strip()
print('F10 cd:', shown_end(message), '| fits:', message.endswith('right_side') and len(message) <= 68)
e.send(alt('r')); e.type(deep + '/left_side/missing.txt\r')
message = e.status().strip()
print('Alt+R, missing:', shown_end(message), '| fits:', message.endswith("doesn't exist.") and len(message) <= 68)
e.send(alt('r')); e.type(deep + '/nowhere/missing.txt\r')
message = e.status().strip()
print('Alt+R, missing folder:', [shown_end(part) for part in message.split(': the folder ')], '| fits:', len(message) <= 68)
e.close()
e = Ed(['--no-restore', '--no-backups'], cwd=d, cols=70, rows=12)
e.type('new'); e.send(alt('w')); e.type(deep + '/left_side/same.txt\r')
question = e.status().strip()
print('Write as an existing file:', shown_end(question), '| fits:', question.endswith('[yn]?') and len(question) <= 68)
e.send('n'); e.close()
print('ok long paths shortened')

# A modified buffer's "*" is right before its name (Mikael's choice: easy to see in a long list), and the names stay lined up.
for name in 'plain.txt', 'changed.txt':
    open(d + '/' + name, 'w').write(name + '\n')
e = Ed(['--no-restore', 'plain.txt', 'changed.txt'], cwd=d)
e.send(alt('n')); e.type('x'); e.send(alt('b'))
print('modified marked:', [line.strip(' ║')[:len('2) *changed.txt')] for line in e.screen.display if ') ' in line and '║' in line])
e.send('esc'); e.close()
# A file in the root folder keeps its folder's separator, so that the column is never empty (never written: a new file).
e = Ed(['--no-restore', '/blite-test-never-written.txt'], cwd=d)
e.send(alt('b')); print('in the root folder:', [line.strip(' ║') for line in e.screen.display if ') ' in line and '║' in line])
e.send('esc'); e.close()
# NO-FILE-BUFFER: the empty buffer of a start without files goes when a file opened replaces it, as it holds nothing to lose; one
# that was changed, or that another window still shows, stays.
def listed():
    e.send(alt('b')); names = buffers(); e.send('esc'); return names
e = Ed(['--no-restore'], cwd=d); e.send(alt('e')); e.type('b1'); e.send('enter'); print('unused, Alt+E b1:', listed()); e.close()
e = Ed(['--no-restore'], cwd=d); e.send(alt('e')); e.type('never-written.txt'); e.send('enter'); print('unused, Alt+E new:', listed())
e.close()
e = Ed(['--no-restore'], cwd=d); e.send('f10'); e.type('edit_file b1'); e.send('enter'); print('unused, F10 edit_file:', listed()); e.close()
e = Ed(['--no-restore'], cwd=d); e.type('x'); e.send(alt('e')); e.type('b1'); e.send('enter'); print('typed in, Alt+E b1:', listed())
e.close()
e = Ed(['--no-restore'], cwd=d); e.send('f3', 'down', alt('e')); e.type('b1'); e.send('enter'); print('in two windows, Alt+E b1:', listed())
e.close()
