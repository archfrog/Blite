from harness import *
import os, re, shutil

# Visible tabs (--show-tabs): an arrow, then dots up to the next tab stop, in a color of their own.
d='/tmp/t_tabs'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
def start(name, text, *args, cols=60, options='--no-borders'):
    global e
    if text is not None: open(d+'/'+name, 'w', newline='').write(text)
    e = Ed(['--no-restore', '--no-backups', '--no-highlight-line', name] + list(args), cwd=d, cols=cols, rows=12, options=options)
def f10(command): e.send('f10'); e.type(command); e.send('enter'); return e.status().split('   ')[0].strip()
def color(x, y=1): c = e.screen.buffer[y][x]; return (c.fg, c.bg) + (('reverse',) if c.reverse else ())
code = '\tint a;\nab\tc\n1234567\tx\n12345678\ty\n中\tz\n/* one\n\ttwo */\nend\t\n'
start('a.c', code); assert not any(c in e.text() for c in '→·'), e.text(); plain = e.text()
print(f10('show_tabs on')); print('\n'.join(e.line(i) for i in range(1, 9))); shown = e.text()
assert [l.replace('→', ' ').replace('·', ' ').rstrip() for l in shown.split('\n')[1:9]] == plain.split('\n')[1:9]
print(f10('show_tabs off')); assert e.text().split('\n')[:9] == plain.split('\n')[:9]; print(f10('show_tabs'), '|', f10('show_tabs')); e.close()
# The option, the setting, and the command line over the setting; other tab widths.
start('a.c', None, '--show-tabs', '--tab-width', '4'); print(repr(e.line(1)), repr(e.line(2)), repr(e.line(3))); e.close()
open(d+'/.blite.cfg', 'w').write('[settings]\nshow_tabs = yes\n')
start('a.c', None); assert e.line(1).startswith('→·······int'), e.line(1); e.close()
start('a.c', None, '--no-show-tabs'); assert e.line(1).startswith('        int'), e.line(1); e.close(); os.remove(d+'/.blite.cfg')
# Typing, moving and copying: the file has tabs, and nothing that is only on the screen.
start('b.txt', 'one\n', '--show-tabs'); e.send('tab'); e.type('x'); assert e.line(1) == '→·······xone' and 'Char: 10' in e.status(), e.text()
e.send('home', alt('l'), 'kp+', 'ins', 'left', 'right', 'right', alt('w')); e.wait_status('Write successful.'); e.close()
assert open(d+'/b.txt').read() == '\txone\n\txone\n', open(d+'/b.txt').read()
# Scrolled sideways, a tab that is cut off by the left edge shows its dots only; one at the right edge stays in its window.
start('c.txt', 'a\tbc\t' + 'x' * 30 + '\n', '--show-tabs', cols=16, options='--borders'); print(repr(e.screen.display[1])); e.send(*['right'] * 24)
print(repr(e.screen.display[1])); e.close()
# Colors: their own in plain text and in a comment; those of a marked block, a search match, trailing tabs and the syntax's own background.
for theme in 'brief', 'dark', 'light', 'mono':
    for depth in '256', '16':
        start('a.c', None, '--show-tabs', '--theme', theme, '--colors', depth)
        tab, normal, comment, trailing = color(0), color(9, 2), color(0, 7), color(3, 8)
        print(theme, depth, 'tab', tab, 'text', normal, 'trailing', trailing, 'in comment', comment == tab)
        assert comment == tab and trailing[1] not in (tab[1], normal[1])
        if theme != 'mono': assert tab[0] != normal[0] and tab[1] == normal[1]
        e.send(alt('l')); block = color(0); assert block == color(8) != tab, block; e.send('esc')
        e.send('f5'); e.type('\\t'); e.send('enter'); match = color(0); assert match not in (tab, normal) and e.line(1).startswith('→·'), (match, e.text())
        e.close()
# The ruler keeps the arrow or the dot.
start('a.c', None, '--show-tabs', '--ruler', '2', '--colors', '256'); assert e.line(1).startswith('→·······') and color(1)[1] != color(2)[1] and color(1)[0] == color(2)[0]; e.close()
print('ok visible tabs')
# F10 tabs takes the columns of the stops, as in BRIEF ("a first column of 4 would put in 3 space tabs"; with several, the last
# two give the distance); F10 tab_width the distance, as --tab-width does. Both show the stops first, then the width, and both
# change only the current buffer. The line '\tx' shows where its first stop is.
start('t.txt', '\tx\n', '--show-tabs', cols=100)
for command in ['tabs 4', 'tabs 5 9', 'tab_width 2', 'tab_width', 'tabs 2 12', 'tab_width 0', 'tab_width 33', 'tab_width x',
                'tab_width 32', 'tabs 34']:
    f10(command); message = e.status().split('UTF-8')[0].strip(); print('%-13s %-66s %r' % (command, message, e.line(1)[:12]))
e.send(alt('e')); e.type('u.txt'); e.send('enter'); f10('tab_width'); print('another buffer:', e.status().split('UTF-8')[0].strip()); e.close()
# Uneven stops, as in BRIEF 3.1 (measured in it): tabs 5 9 20 puts the letters after Tab at 5, 9, 20, then every 11: 31, 42.
def message(): return e.status().split('UTF-8')[0].strip()
def char(): return int(re.search(r'Char: (\d+)', e.status()).group(1))
start('u.txt', '', cols=100); print('tabs 5 9 20:', f10('tabs 5 9 20'))
for letter in 'abcde': e.send('tab'); e.type(letter)
print('letters at:', [i + 1 for i, c in enumerate(e.line(1)) if c in 'abcde'])
e.send(alt('w')); e.wait_status('Write successful.'); print('file:', repr(open(d+'/u.txt').read()))
back = []
for _ in range(6): e.send('stab'); back.append(char())
print('Shift+Tab from the end:', back)
e.close()
# Commas or spaces; the prompt asks a stop at a time, as BRIEF does, until an empty answer, and Esc forgets them all.
start('v.txt', '\tx\n', cols=100)
for command in 'tabs 5,9,20', 'tabs 5, 9, 20', 'tabs 3,5', 'tab_width':
    print('%-14s %s' % (command, f10(command)))
e.send('f10'); e.type('tabs'); e.send('enter'); asked = [message()]
for answer in '6', '10,12':
    e.type(answer); e.send('enter'); asked.append(message())
e.send('enter'); print('prompt:', asked[0], '| asked again:', asked[1] == asked[0] == asked[2], '| done:', message())
e.send('f10'); e.type('tabs'); e.send('enter'); e.type('7'); e.send('enter', 'esc'); print('Esc:', repr(message()), '|', f10('tab_width'))
e.send('f10'); e.type('tabs'); e.send('enter', 'enter'); print('empty at once:', repr(message()), '|', f10('tab_width'))
for command in 'tabs 9 5', 'tabs 5 5', 'tabs 1', 'tabs 10000', 'tabs 5 40', 'tabs x', 'tabs 5,,x', 'tabs ' + ' '.join(str(c) for c in range(2, 35)):
    print('%-14s %s | %s' % (command[:14], f10(command), f10('tab_width')))
e.close()
# A block is indented to the next stop and outdented to the one before, with tabs or with spaces.
def indented(*args):
    steps = []
    for keys in ['tab'], ['tab'] * 2, ['tab'] * 3, ['tab'] * 3 + ['stab']:
        start('w.txt', 'a\nb\n', '--tab-width', '8', *args); f10('tabs 5 9 20'); e.send(alt('l'), 'down', *keys)
        e.send(alt('l'), alt('w')); e.wait_status('Write successful.'); steps.append(open(d+'/w.txt').read().split('\n')[:2]); e.close()
    assert all(a[:-1] == b[:-1] for a, b in steps), steps  # both lines the same
    return [a for a, b in steps]
print('block, tabs:  ', indented('--use-tabs'))
print('block, spaces:', [len(s) - 1 for s in indented('--no-use-tabs')])
# In a project, the session keeps the stops chosen for a buffer, as tabs takes them; a buffer left alone gets none, and so keeps
# following --tab-width. A damaged tab_stops skips its buffer, as other damage does.
p = d + '/project'; os.makedirs(p); open(p + '/.blite.cfg', 'w').write('')
for name in 'one.txt', 'two.txt', 'three.txt': open(p + '/' + name, 'w').write('x\n')
e = Ed(['--no-backups', 'one.txt', 'two.txt', 'three.txt'], cwd=p, cols=100, rows=12)
f10('tabs 5 9 20'); e.send(alt('n')); f10('tab_width 4'); e.send(alt('x')); e.wait_exit()
print('session:', [l for l in open(p + '/.blite.cfg').read().split('\n') if l.startswith(('path', 'tab_stops'))])
e = Ed(['--no-backups'], cwd=p, cols=100, rows=12, options='--no-borders')
stops = {}
for _ in range(3): stops[e.line(0).strip('═ ').split('/')[-1]] = f10('tab_width'); e.send(alt('n'))
print('restored:', sorted(stops.items())); e.send(alt('x')); e.wait_exit()
text = open(p + '/.blite.cfg').read()
open(p + '/.blite.cfg', 'w').write(text.replace('tab_stops = "5 9 20"', 'tab_stops = "9 5"'))
e = Ed(['--no-backups'], cwd=p, cols=100, rows=12); e.send(alt('b')); print('damaged:', sorted(l.strip(' ║').split()[1] for l in e.screen.display if ')' in l)); e.close()
print('ok uneven tab stops')
# Tab and Shift+Tab on a marked block rewrite each line's whole indentation in the style use_tabs asks for, never a mixture of tabs
# and spaces, and also shift lines without indentation (both unlike BRIEF, on purpose). Empty lines stay empty.
block = '    a\n\tb\n \t c\n\nd\n'                       # spaces, a tab, both, an empty line, no indentation (tab width 4)
def shifted(key, *args):
    start('i.txt', block, '--tab-width', '4', *args); e.send(alt('l'), 'down', 'down', 'down', 'down', key, alt('l'), alt('w'))
    e.wait_status('Write successful.'); e.close(); return open(d+'/i.txt', newline='').read()
for key, use_tabs, expected in [('tab', '--use-tabs', '\t\ta\n\t\tb\n\t\tc\n\n\td\n'),
                                ('tab', '--no-use-tabs', '        a\n        b\n        c\n\n    d\n'),
                                ('stab', '--use-tabs', 'a\nb\n\tc\n\nd\n'),
                                ('stab', '--no-use-tabs', 'a\nb\n    c\n\nd\n')]:
    result = shifted(key, use_tabs); assert result == expected, (key, use_tabs, result)
print('ok indenting a block')
