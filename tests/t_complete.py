from harness import *
import os, re, shutil

# Tab at the prompts: completing file names and F10 commands, and the list to choose from.
d = suite_folder(); os.makedirs(d+'/source/deep'); os.makedirs(d+'/æbler')
for name in 'main.c', 'main.h', 'make.txt', 'notes.txt', 'prog.o', '.hidden', 'source/one.c', 'source/two.c', 'source/deep/three.c', 'æbler/æble.txt', 'æbler/æblegrød.txt', 'my file.txt':
    open(d+'/'+name, 'w').write(name + '\n')
def start(*args, cols=90, rows=32, env=None):
    global e
    e = Ed(['--no-restore', '--no-backups'] + list(args), cwd=d, cols=cols, rows=rows, env=env)
def popup():
    """The title and the items of the list being shown; None if there is none."""
    rows = e.screen.display; top = [i for i, r in enumerate(rows) if '╔' in r]
    if not top: return None
    items = []
    for r in rows[top[0] + 1:]:
        if '╚' in r: break
        items.append(re.sub(' {2,}', '  ', r[r.index('║') + 1:r.rindex('║')].strip()))
    title = rows[top[0]]; return title[title.index('╔'):title.index('╗')].strip(' ╔═'), items
def status(): return e.status().strip()
def message(): return status().split('   ')[0]

# Files: as far as all names agree, then the list. Programs, object files and hidden files are left out.
start(); e.send(alt('e')); e.type('m'); e.send('tab'); print(popup()); e.send('esc'); assert status() == 'File: m' and popup() is None, status()
e.type('a'); e.send('tab'); print(popup()); e.type('i'); print(popup()); e.type('x'); assert popup()[0].endswith('mai'), popup()
# Choosing a file in Alt+E opens it at once.
e.send('bksp', 'bksp', 'bksp'); print(popup()); e.type('main.'); e.send('down', 'enter'); assert popup() is None, popup()
assert e.line(1) == 'main.h' and 'main.h' in e.line(0), e.text()
# One match, a folder, and going on inside it.
e.send(alt('e')); e.type('no'); e.send('tab'); assert status() == 'File: notes.txt', status(); e.send('esc', alt('e')); e.type('so'); e.send('tab'); assert status() == 'File: source/', status()
# Choosing a folder shows what is in it, Backspace goes back up, and choosing a file there opens it.
# A navigator, as in Midnight Commander: ".." goes up, to the full path above the current folder, selecting the folder left.
e.send('tab'); print(popup()); e.send('enter'); print('folder chosen:', popup()); e.send('bksp'); print('Backspace:', popup())
e.send('up', 'enter'); print('..:', popup()[0]); e.send('bksp'); print('Backspace above the start:', popup()[0])
e.send('enter'); print('Enter on the folder left:', popup()[0], popup()[1][:3])
e.type('so'); e.send('enter', 'enter', 'down', 'enter'); assert popup() is None and e.line(1) == 'source/deep/three.c', e.text()
# Left goes up as Backspace does, and Right opens or chooses as Enter does. (The names start from the buffer's folder, source/deep.)
e.send(alt('e')); e.type('../'); e.send('tab'); print(popup()); e.send('right'); print('Right on deep/:', popup()); e.send('left')
print('Left:', popup()); e.send('down', 'right'); assert popup() is None and e.line(1) == 'source/one.c', e.text()
e.send(alt('e')); e.type(d + '/main.c'); e.send('enter')   # back to a buffer in the folder Blite started in
e.send(alt('e'), 'tab'); print(popup()); e.type('source/'); print(popup()); e.send('bksp'); print(popup()); e.send('esc'); assert status() == 'File:', status(); e.send('esc')
# Letters outside ASCII are not cut in half; spaces; no matches; hidden files; the home folder; Tab and Shift+Tab move in the list.
e.send(alt('e')); e.type('æ'); e.send('tab'); assert status() == 'File: æbler/', status(); e.send('tab'); assert status() == 'File: æbler/æble', status(); e.send('tab'); print(popup()); e.type('g'); print(popup())
e.send('enter'); assert e.line(1) == 'æbler/æblegrød.txt', e.text()  # chosen: opened at once
e.send(alt('e')); e.type(d + '/main.c'); e.send('enter')   # back to a buffer in the folder Blite started in
e.send(alt('e')); e.type('my'); e.send('tab', 'enter'); assert e.line(1) == 'my file.txt', e.text()
e.send(alt('e')); e.type('zz'); e.send('tab'); assert 'No matches.' in e.text() and status() == 'File: zz', status(); e.type('z'); assert 'No matches.' not in e.text(); e.send('esc')
e.send(alt('e')); e.type('.h'); e.send('tab'); assert status() == 'File: .hidden', status(); e.send('esc'); e.send(alt('e')); e.type('main.'); e.send('tab', 'tab', 'enter'); assert e.line(1) == 'main.h', e.text()
e.send(alt('e')); e.type('main.'); e.send('tab', 'tab', 'stab', 'enter'); assert e.line(1) == 'main.c', e.text(); e.close()
start(env={'HOME': d}); e.send(alt('e')); e.type('~'); e.send('tab'); assert status() == 'File: ~/', (status(), e.ended); e.type('not'); e.send('tab', 'enter'); assert e.line(1) == 'notes.txt'
e.send(alt('e')); e.type('/no/such/'); e.send('tab'); assert 'No matches.' in e.text(); e.send('esc'); e.close()
# "~" is the home folder only alone or before a separator: "~notes.txt" is a file of that name in the current folder, also when
# completed, and Alt+O writes "~copy.txt" there (the home folder is another one, so a "~" taken as it would miss both).
open(d+'/~notes.txt', 'w').write('tilde notes\n')
start(env={'HOME': d+'/source'}); e.send(alt('e')); e.type('~notes.txt'); e.send('enter')
print('~notes.txt:', repr(e.line(1)), '|', e.line(0).strip('═ '))
e.send(alt('e')); e.type('~no'); e.send('tab'); print('~no, Tab:', status()); e.send('esc', 'esc')
e.send(alt('o')); e.send(*['bksp'] * 12); e.type('~copy.txt'); e.send('enter', alt('w'))
print('Alt+O ~copy.txt:', os.path.exists(d+'/~copy.txt'), os.path.exists(d+'/sourcecopy.txt'), '|', e.line(0).strip('═ '))
e.close()
os.remove(d+'/~notes.txt'); os.remove(d+'/~copy.txt')

# F10: commands with what they do, then their values.
def tab(text, *keys): e.send('esc', 'esc', 'f10'); e.type(text); e.send('tab', *keys); return popup() or status()
start('main.c', rows=40); title, items = tab(''); assert items[-1].startswith('write_buffer'), 'the screen is too low for all commands'; print(title); print('\n'.join(items))
for text in 'so', 'SO', 'th', 'theme d', 'theme', 'sh', 'use', 'ex', 's', 't', 'to', 'theme ', 'theme x', 'line_ending c', 'sort ', 'sort n', 'sort nocase ', 'sort nocase reverse ', 'highlight_line o', 'colors 1', 'ruler ', \
            'exit ', 'zzz', 'zzz x', 'indent', 'indent o', 'syntax c', 'syntax CSH', 'syntax on', 'syntax o', '  so', 'cd ', 'cd source/', 'edit_file so', 'edit_file my', 'del source/o', 'theme dark x': print(repr(text), tab(text))
assert len(tab('syntax ')[1]) > 20; e.type('pyth'); assert popup() == ('Command: syntax pyth', ['python  Python']), popup(); e.send('enter', 'enter'); assert 'Syntax coloring on (python)' in e.status(), e.status()
# Every command that is offered works, and the choice only fills in the prompt.
e.send('f10'); e.type('the'); e.send('tab', 'tab', 'down', 'enter'); assert status() == 'Command: theme dark', status(); e.send('enter'); assert 'Theme dark' in e.status(), e.status()
e.send('f10'); e.type('edit_file my'); e.send('tab', 'enter'); assert e.line(1) == 'my file.txt', e.text()
for item in items:
    name = item.split('  ')[0]
    if name == 'exit': continue
    e.send('f10'); e.type(name); e.send('enter'); assert 'Unknown command' not in e.status(), name; e.send('esc')
# The names used before the F10 commands had the settings' names still work (BRIEF's use_tab_char too), but aren't offered.
for name in 'use_tab_char off', 'use_tab_char on', 'autoindent off', 'indent on', 'syntax_coloring off', 'syntax_coloring':
    e.send('f10'); e.type(name); e.send('enter'); print('%-20s' % name, message())
print('not offered:', [n for n in ('use_tab_char', 'autoindent', 'indent') if any(i.split('  ')[0] == n for i in items)])
e.send('f10'); e.type('nonsense'); e.send('enter'); print(message()); e.close()
# The other prompts have no completion; a small screen; a playback chooses the same.
start('main.c', cols=40, rows=10); e.send('f5'); e.type('ma'); e.send('tab'); assert popup() is None and 'ma' in status(), status(); e.send('esc', 'f10', 'tab'); title, items = popup(); assert title == 'Command:' and len(items) == 4, items
e.send('end'); assert popup()[1][-1].startswith('write_buffer'), popup(); e.send('esc', 'esc'); e.close()
start('main.c'); e.send('f7', 'f10'); e.type('theme '); e.send('tab', 'down', 'down', 'enter', 'enter', 'f7'); e.send('f10'); e.type('theme dark\r'); e.send('f8', wait=0.5); assert 'Theme light' in e.status(), e.status(); e.close()
# A folder with nothing to show stays open: Backspace goes back, Enter takes the folder as the answer, Esc goes back to the question.
os.makedirs(d + '/empty'); start(); e.send(alt('e')); e.type('e'); e.send('tab'); print('one match:', status())
e.send('esc', alt('e')); e.send('tab'); e.type('e'); print(popup()); e.send('enter'); print('empty folder:', popup())
e.type('x'); print('typing there:', popup()); e.send('bksp'); print('Backspace:', popup()[0], len(popup()[1]), 'names')
e.send('end', 'up', 'up'); print(popup()[1][-3:]); e.type('e'); e.send('enter'); e.send('esc'); print('Esc:', repr(status()), popup())
e.send('tab'); e.type('e'); e.send('enter', 'enter'); print('Enter:', repr(status()), popup()); e.send('esc')
# Alt+R reads a chosen file at once; the questions that write only take the name, as writing could replace a file.
e.send(alt('r')); e.type('source/'); e.send('tab', 'down', 'enter'); print('Alt+R:', popup(), repr(e.line(1)))
e.close()
start('main.c'); e.send(alt('o'))
for _ in range(10): e.send('bksp')
e.type('source/'); e.send('tab', 'down', 'enter'); print('Alt+O:', status(), popup()); e.send('esc'); e.close()
os.rmdir(d + '/empty')
# A list is only as wide as its names and its title need, and at least 20 columns, as the help's menus.
def width():
    top = [r for r in e.screen.display if '╔' in r][0]; return top.index('╗') - top.index('╔') + 1
os.makedirs(d + '/wide'); open(d + '/wide/a_rather_long_name_for_a_file.txt', 'w').write('x\n'); open(d + '/wide/b.txt', 'w').write('x\n')
start(); e.send(alt('e')); e.type('ma'); e.send('tab'); print('width:', width(), popup())
e.send('esc', 'esc', alt('e')); e.type('wide/'); e.send('tab'); print('width:', width(), popup()); e.send('esc', 'esc'); e.close()
shutil.rmtree(d + '/wide')
print('ok completion')

# Up and Down at the prompts go through earlier answers of the same kind. The first Up skips an answer equal to the one shown
# (the search prompt opens with the last pattern), Up stops at the oldest, and Down past the newest brings back what was there
# before the first Up: the answer filled in, or text begun. An earlier answer can be edited before Enter; a repeated answer is
# kept once; and each kind of question has its own list.
start('main.c')
def prompt(): return e.status().split('   ')[0].strip()
def walk(*keys): return ' | '.join([prompt()] + [(e.send(key), prompt())[1] for key in keys])
for pattern in 'main', 'one', 'two', 'two':
    e.send('f5'); e.type(pattern); e.send('enter')
e.send('f5'); print('history, search:', walk('up', 'up', 'up', 'up', 'down', 'down', 'down'))
e.send('esc', 'f5'); e.type('begun'); print('history, typed:', walk('up', 'up', 'down', 'down', 'down'))
e.send('up', 'up', 'end', 'bksp'); e.type('ce'); print('history, edited:', walk('enter'))
e.send('f5'); print('  then:', walk('up', 'up'))
e.send('esc', 'f10'); e.type('swap_anchor'); e.send('enter', 'f10'); print('history, F10:', walk('up', 'up', 'down', 'down'))
e.send('esc', alt('e')); print('history, file names:', walk('up')); e.send('esc'); e.close()

# A bracketed paste at a prompt puts only its first line in, where the cursor is. Alt+Q puts the next key in as it is: Tab as a
# tab (which F5 then finds), a letter as itself; a key without a character (Enter, Esc) puts nothing in and doesn't answer.
open(d + '/tabbed.txt', 'w').write('no tab here\nsome\tthing\n')
start('tabbed.txt')
e.send('f5'); e.type('\x1b[200~two\nthree\x1b[201~'); print('paste, two lines:', repr(prompt()))
e.send('home'); e.type('one '); e.send('end'); e.type(' and \x1b[200~four\r\nfive\x1b[201~'); print('paste, into text:', repr(prompt()))
e.send('esc', 'f5'); e.type('e'); e.send(alt('q'), 'tab'); e.type('t')
print('Alt+Q Tab:', repr(prompt()), '->', (e.send('enter'), e.cursor())[1], repr(message()))
e.send('f5'); e.type('x'); e.send(alt('q'), 'enter'); print('Alt+Q Enter:', repr(prompt()))
e.send(alt('q'), 'esc'); print('Alt+Q Esc:', repr(prompt())); e.send(alt('q')); e.type('y'); print('Alt+Q y:', repr(prompt()))
e.send('esc'); e.close()
print('ok pasting and quoting at the prompts')

# A name typed at a file question starts from the current buffer's folder, not from where Blite started (Mikael's choice), and Tab
# lists that folder: Alt+E (also with a wildcard), Alt+R, Alt+W of a block, Alt+O (which fills in the file's name alone), F10
# edit_file and del. A buffer without a file starts from the current folder, and so does F10 cd; ../, full paths and ~ work as
# before.
here = d + '/here'; os.makedirs(here + '/sub')
open(here + '/sub/a.txt', 'w').write('one\n'); open(here + '/sub/c.txt', 'w').write('see\n'); open(here + '/top.txt', 'w').write('top\n')
open(here + '/sub/c2.txt', 'w').write('see 2\n')
e = Ed(['--no-restore', '--no-backups', 'sub/a.txt'], cwd=here, cols=90, rows=32, env={'HOME': here})
title = lambda: e.line(0).strip(' ─═').replace(here, 'H')
e.send(alt('e')); e.type('c'); e.send('tab'); print('folder, Alt+E Tab:', popup()); e.send('esc', 'esc')
# ".." goes to the folder above the buffer's (its full path), not above the current folder, and Backspace goes up once more.
e.send(alt('e'), 'tab'); print('folder, Alt+E Tab, nothing typed:', popup())
e.send('up', 'enter'); shown = popup(); print('  ..:', shown[0].replace(here, 'H'), shown[1][:4])
e.send('bksp'); print('  Backspace:', popup()[0].replace(here, 'H'), popup()[1][:3]); e.send('esc', 'esc')
e.send(alt('e')); e.type('c.txt'); e.send('enter'); print('folder, Alt+E c.txt:', title()); e.send(alt('-'))
e.send(alt('e')); e.type('../top.txt'); e.send('enter'); print('folder, Alt+E ../top.txt:', title()); e.send(alt('-'))
e.send(alt('e')); e.type('~/top.txt'); e.send('enter'); print('folder, Alt+E ~/top.txt:', title()); e.send(alt('-'))
e.send(alt('e')); e.type('c*.txt'); e.send('enter'); print('folder, Alt+E c*.txt:', message(), title()); e.send(alt('-'), alt('-'))
e.send('f10'); e.type('edit_file c.txt'); e.send('enter'); print('folder, F10 edit_file c.txt:', title()); e.send(alt('-'))
e.send(alt('r')); e.type('c.txt'); e.send('enter'); print('folder, Alt+R c.txt:', message(), [e.line(i) for i in (1, 2)]); e.send(alt('u'))
e.send(alt('l'), alt('w')); e.type('b.txt'); e.send('enter'); print('folder, Alt+W block b.txt:', message(), sorted(os.listdir(here + '/sub')))
e.send(alt('o')); print('folder, Alt+O fills in:', repr(prompt())); e.send('enter'); print('  Enter:', repr(message()))
e.send(alt('o')); e.send(*['bksp'] * 5); e.type('new.txt'); e.send('enter'); print('folder, Alt+O new.txt:', title())
e.send('f10'); e.type('del b.txt'); e.send('enter'); print('folder, F10 del b.txt:', message(), sorted(os.listdir(here + '/sub')))
e.send('f10'); e.type('cd'); e.send('enter'); print('folder, F10 cd:', message().replace(here, 'H'))
e.close()
# OPEN-FILE-WILDCARDS: Tab after a pattern lists the files it matches, as Enter would open them, instead of "No matches.": one
# is completed, several are chosen from; typing extends the pattern, and Backspace takes back as much as makes it match again.
start()
for typed in ('m*', '*.c', 'source/*.c', 'z*'):
    e.send(alt('e')); e.type(typed); e.send('tab'); print('pattern', typed + ':', popup() or repr(prompt()), status()[:11]); e.send('esc', 'esc', 'esc')
e.send(alt('e')); e.type('*.txt'); e.send('tab', 'bksp'); print('pattern *.txt, Bksp:', popup())
e.send('esc', 'esc'); e.send(alt('e')); e.type('ma*'); e.send('tab', 'down', 'enter'); print('pattern ma*, Down, Enter:', title())
e.close()
# A Tab with nothing more to add opens the list anyway, with the name selected, so that a folder with one file still has its list
# and its ../; and `..` is completed with the separator, as other folders are.
os.makedirs(d + '/single', exist_ok=True); open(d + '/single/only.txt', 'w').write('x\n'); start()
e.send(alt('e')); e.type('single/'); e.send('tab'); print('one file, Tab:', repr(prompt()), popup())
e.send('tab'); print('  Tab again:', popup()); e.send('enter'); print('  Enter:', title())
e.send(alt('e')); e.type('single/..'); e.send('tab'); print('.. Tab:', repr(prompt())); e.send('esc', 'esc')
e.send('f10'); e.type('exit'); e.send('tab', 'enter'); print('F10 exit, Tab, Enter:', repr(prompt())); e.send('esc', 'esc')
e.close()
e = Ed(['--no-restore', '--no-backups'], cwd=here, cols=90, rows=32); e.type('x'); e.send(alt('w')); e.type('unnamed.txt'); e.send('enter')
print('folder, a buffer without a file:', message(), sorted(n for n in os.listdir(here) if n.endswith('.txt'))); e.close()
