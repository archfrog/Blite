from harness import *
import os, shutil

# The highlight of the current line (--highlight-line): a background for the row with the cursor, in the current window only.
d = suite_folder(); os.makedirs(d)
open(d+'/a.c', 'w').write('int one; /* x */  \nint two;\n\treturn 3;\n中文 four\n')
def start(*args, options='--no-borders', depth='256'):
    global e
    e = Ed(['--no-restore', '--colors', depth, 'a.c'] + list(args), cwd=d, cols=40, rows=10, options=options)
def f10(command): e.send('f10'); e.type(command); e.send('enter'); return e.status().split('   ')[0].strip()
def cell(y, x): c = e.screen.buffer[y][x]; return c.fg, c.bg
def backgrounds(y): return [cell(y, x)[1] for x in range(40)]
def row(y):
    """The backgrounds of a row, as "color x count"."""
    runs = []
    for background in backgrounds(y):
        if runs and runs[-1][0] == background: runs[-1][1] += 1
        else: runs.append([background, 1])
    return ' '.join('%sx%d' % tuple(run) for run in runs)
for theme in 'brief', 'dark', 'light':
    start('--no-highlight-line', '--theme', theme); text = [cell(1, x) for x in range(40)]; assert row(2) == cell(5, 0)[1] + 'x40', row(2)
    print(theme, f10('highlight_line on')); print(row(1)); print(row(2)); line = cell(1, 0)[1]; assert line != cell(2, 0)[1]
    assert [cell(1, x)[0] for x in range(40)] == [c[0] for c in text] and cell(1, 16) == text[16], 'the text keeps its colors, and the trailing spaces'
    e.send('down', 'down', 'down'); assert row(4) == line + 'x40' and line not in row(1) + row(2) + row(3), row(4)
    e.send('cpgdn'); e.send('down', 'down'); assert sum(line in row(y) for y in range(1, 9)) == 1
    print(f10('highlight_line off')); assert not any(line in row(y) for y in range(1, 9)); e.close()
# A marked block and a search match are drawn over it; a tab, shown or not, is part of it.
start('--highlight-line', '--show-tabs'); line = cell(2, 0)[1]; current = cell(1, 0)[1]
e.send(alt('c'), 'right', 'right'); print('columns', row(1)); e.send('esc', alt('l')); assert current not in row(1), row(1)
e.send('esc', 'f5'); e.type('two'); e.send('enter'); print('match', row(2)); e.send('down', 'home'); print('tab', row(3), repr(e.line(3)), cell(3, 0)[0] != cell(3, 12)[0]); e.close()
# The ruler is seen where it crosses the line, in every theme, also in the middle of a wide character.
for theme in 'brief', 'dark', 'light':
    start('--highlight-line', '--theme', theme, '--ruler', '30'); print('ruler', theme, row(1), '|', row(2))
    assert backgrounds(1)[29] != backgrounds(1)[28] and backgrounds(1)[28] == backgrounds(1)[30]; e.close()
start('--highlight-line', '--ruler', '2'); e.send('down', 'down', 'down'); print('wide', row(4), e.line(4)); e.close()
# Only in the current window, over its whole width but not its borders.
start('--highlight-line', options='--borders'); print('borders', row(1)); e.send('f3', 'right'); print('two', row(1)); e.send('f1', 'left'); print('two', row(1)); e.close()
# On by default; the setting; nothing in 16 colors or mono, and F10 says why.
open(d+'/.blite.cfg', 'w').write('')
start(); assert row(1) != row(2); e.close()
open(d+'/.blite.cfg', 'w').write('[settings]\nhighlight_line = no\n')
start(); assert cell(1, 0)[1] == cell(2, 0)[1]; e.close()
start('--highlight-line'); assert cell(1, 0)[1] != cell(2, 0)[1]; e.close(); start('--no-highlight-line'); assert 'x40' in row(2) and cell(1, 0)[1] == cell(2, 0)[1]; e.close()
for args in ((), ('--theme', 'mono')):
    start(*args, depth='256' if args else '16'); assert cell(1, 0)[1] == cell(2, 0)[1]; f10('highlight_line off'); e.send('f10'); e.type('highlight_line'); e.send('enter'); print(e.status()); e.close()
print('ok current line')

# After F10 theme or colors, the colors are what a fresh start with them gives: the trailing spaces' green (which the highlighter
# keeps until the colors change), a keyword, plain text and the current line's highlight.
def colors_seen(): return [cell(1, 0), cell(1, 4), cell(1, 16), cell(2, 0)]   # "int", "one", a trailing space, the next line
fresh = {}
for theme in 'brief', 'dark', 'light', 'mono':
    for depth in '16', '256':
        start('--theme', theme, depth=depth); fresh[theme, depth] = colors_seen(); e.close()
for depth_first in '256', '16':
    start(depth=depth_first)
    for theme in 'dark', 'mono', 'light', 'brief':
        for depth in ('16', '256') if depth_first == '256' else ('256', '16'):
            f10('theme ' + theme); f10('colors ' + depth)
            print('recolor to %s, %s colors (from %s):' % (theme, depth, depth_first), colors_seen() == fresh[theme, depth],
                  'trailing space:', cell(1, 16))
    e.close()
