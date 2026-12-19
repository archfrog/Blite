from harness import *
import os, re, shutil

# Tab at the prompts: completing file names and F10 commands, and the list to choose from.
d='/tmp/t_complete'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d+'/source/deep'); os.makedirs(d+'/æbler')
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
e.send('bksp', 'bksp', 'bksp', 'bksp'); print(popup()); e.type('main.'); e.send('down', 'enter'); assert status() == 'File: main.h' and popup() is None, status()
e.send('enter'); assert e.line(1) == 'main.h', e.text()
# One match, a folder, and going on inside it.
e.send(alt('e')); e.type('no'); e.send('tab'); assert status() == 'File: notes.txt', status(); e.send('esc', alt('e')); e.type('so'); e.send('tab'); assert status() == 'File: source/', status()
e.send('tab'); print(popup()); e.send('enter'); assert status() == 'File: source/deep/', status(); e.send('tab'); assert status() == 'File: source/deep/three.c', status(); e.send('enter'); assert e.line(1) == 'source/deep/three.c'
e.send(alt('e'), 'tab'); print(popup()); e.type('source/'); print(popup()); e.send('bksp'); print(popup()); e.send('esc'); assert status() == 'File:', status(); e.send('esc')
# Letters outside ASCII are not cut in half; spaces; no matches; hidden files; the home folder; Tab and Shift+Tab move in the list.
e.send(alt('e')); e.type('æ'); e.send('tab'); assert status() == 'File: æbler/', status(); e.send('tab'); assert status() == 'File: æbler/æble', status(); e.send('tab'); print(popup()); e.type('g'); print(popup())
e.send('enter', 'enter'); assert e.line(1) == 'æbler/æblegrød.txt', e.text()
e.send(alt('e')); e.type('my'); e.send('tab', 'enter'); assert e.line(1) == 'my file.txt', e.text()
e.send(alt('e')); e.type('zz'); e.send('tab'); assert 'No matches.' in e.text() and status() == 'File: zz', status(); e.type('z'); assert 'No matches.' not in e.text(); e.send('esc')
e.send(alt('e')); e.type('.h'); e.send('tab'); assert status() == 'File: .hidden', status(); e.send('esc'); e.send(alt('e')); e.type('main.'); e.send('tab', 'tab', 'enter'); assert status() == 'File: main.h', status(); e.send('esc')
e.send(alt('e')); e.type('main.'); e.send('tab', 'tab', 'stab', 'enter'); assert status() == 'File: main.c', status(); e.send('esc'); e.close()
start(env={'HOME': d}); e.send(alt('e')); e.type('~'); e.send('tab'); assert status() == 'File: ~/', (status(), e.ended); e.type('not'); e.send('tab', 'enter'); assert e.line(1) == 'notes.txt'
e.send(alt('e')); e.type('/no/such/'); e.send('tab'); assert 'No matches.' in e.text(); e.send('esc'); e.close()

# F10: commands with what they do, then their values.
def tab(text, *keys): e.send('esc', 'esc', 'f10'); e.type(text); e.send('tab', *keys); return popup() or status()
start('main.c'); title, items = tab(''); print(title); print('\n'.join(items))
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
e.send('f10'); e.type('nonsense'); e.send('enter'); print(message()); e.close()
# The other prompts have no completion; a small screen; a playback chooses the same.
start('main.c', cols=40, rows=10); e.send('f5'); e.type('ma'); e.send('tab'); assert popup() is None and 'ma' in status(), status(); e.send('esc', 'f10', 'tab'); title, items = popup(); assert title == 'Command:' and len(items) == 4, items
e.send('end'); assert popup()[1][-1].startswith('write_buffer'), popup(); e.send('esc', 'esc'); e.close()
start('main.c'); e.send('f7', 'f10'); e.type('theme '); e.send('tab', 'down', 'down', 'enter', 'enter', 'f7'); e.send('f10'); e.type('theme dark\r'); e.send('f8', wait=0.5); assert 'Theme light' in e.status(), e.status(); e.close()
print('ok completion')
