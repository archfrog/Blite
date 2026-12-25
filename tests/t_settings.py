from harness import *
import os, re, shutil

# Settings: BLITE_FLAGS, a project's [settings] in .blite.cfg, and the command line, each overriding the one before; reporting
# bad settings; and keeping [settings] edited while blite runs.
d = '/tmp/t_settings'
shutil.rmtree(d, ignore_errors=True)
os.makedirs(d + '/sub')
cfg = d + '/.blite.cfg'
NO_FLAGS = {'BLITE_FLAGS': '', 'BFLAGS': ''}


def start(args, cwd=d, env=None, cols=110):
    global e
    e = Ed(args, cwd=cwd, cols=cols, rows=16, env=dict(NO_FLAGS, **(env or {})))


def f10(command):
    """Runs an F10 command and returns the status line's message."""
    e.send('f10'); e.type(command); e.send('enter')
    return re.sub(r'\s{3,}.*$', '', e.status().strip())


def typed_bytes(name, keys):
    """Types into a new file, saves it, exits, and returns the file's bytes."""
    for key in keys:
        if key in K:
            e.send(key)
        else:
            e.type(key)
    e.send(alt('w')); e.send(alt('x')); e.wait_exit()
    data = open(d + '/sub/' + name, 'rb').read()
    os.remove(d + '/sub/' + name)
    return data


def report(label, name, keys):
    print(label, '| ruler:', f10('ruler'), '| theme:', f10('theme'), '|', repr(typed_bytes(name, keys)))


# 1. Defaults: no project file, and the old BFLAGS is not read.
start(['one.txt'], cwd=d + '/sub', env={'BFLAGS': '--no-use-tabs --tab-width=4 --ruler=10'})
report('1 defaults', 'one.txt', ['\t', 'x', 'enter', 'y'])

# 2. BLITE_FLAGS alone.
start(['two.txt'], cwd=d + '/sub', env={'BLITE_FLAGS': '--no-use-tabs --tab-width=4 --ruler 10 --theme dark'})
report('2 BLITE_FLAGS', 'two.txt', ['\t', 'x', 'enter', 'y'])

# 3. A project's [settings], found from a subfolder, override BLITE_FLAGS.
open(cfg, 'w').write('# project\n[settings]\ntab_width = 2\nuse_tabs = no\nauto_indent = no\nruler = 20\ntheme = light\n'
                     'colors = 16\n')
start(['three.txt'], cwd=d + '/sub', env={'BLITE_FLAGS': '--tab-width=4 --ruler=10 --theme dark'})
report('3 project', 'three.txt', ['\t', 'x', 'enter', 'y'])

# 4. The command line overrides both; a later [settings] section wins over an earlier one.
open(cfg, 'a').write('[settings]\ntab_width = 3\nruler = off\nuse_tabs = yes\n')
start(['--tab-width', '6', '--theme', 'mono', 'four.txt'], cwd=d + '/sub', env={'BLITE_FLAGS': '--tab-width=4'})
report('4 command line', 'four.txt', ['\t', 'x'])

# 5. Backups: off by default (since 2.1.0), on in the project, and off again there.
def backups_made(project_settings):
    for name in os.listdir(d + '/sub'):
        if name.endswith('.bak'):
            os.remove(d + '/sub/' + name)
    open(d + '/sub/b.txt', 'w').write('b\n')
    open(cfg, 'w').write(project_settings)
    start(['b.txt'], cwd=d + '/sub')
    e.type('!'); e.send(alt('w')); e.send(alt('x')); e.wait_exit()
    return sorted(name for name in os.listdir(d + '/sub') if name.endswith('.bak'))


print('5 default:', backups_made(''), '| backups = yes:', backups_made('[settings]\nbackups = yes\n'), '| backups = no:',
      backups_made('[settings]\nbackups = no\n'))

# 6. Bad settings are reported and skipped; the good ones still apply. --no-restore does not turn settings off.
open(cfg, 'w').write('[settings]\ntab_width = 40\nuse_tabs = maybe\nruler = 12\nthme = dark\ntheme = purple\ncolors = 24\n'
                     'bad line\n')
start(['--no-restore', 'six.txt'], cwd=d + '/sub', cols=250)
for part in re.sub(r'\s{3,}UTF-8.*$', '', e.status().strip()).split('; '):
    print('6', part)
print('6 ruler still set:', f10('ruler'))
e.send(alt('x')); e.wait_exit()

# 7. [settings] changed while blite runs (here in blite itself) survive the session save at exit.
open(cfg, 'w').write('[settings]\ntab_width = 4\n')
start(['a.txt', '.blite.cfg'])
e.send(alt('n'))                                     # the .blite.cfg buffer
e.send('cpgdn', 'end', 'enter'); e.type('ruler = 50')
e.send(alt('w'))
e.send(alt('x')); e.wait_exit()
text = open(cfg).read()
print('7 settings now:', re.search(r'\[settings\][^\[]*', text).group(0).split('\n')[:3])
print('7 session written too:', '[session]' in text)
start(['a.txt'])
print('7 next start:', f10('ruler'))
e.send(alt('x')); e.wait_exit()

# 8. The global ~/.config/blite/blite.cfg ($XDG_CONFIG_HOME/blite here) overrides BLITE_FLAGS, which still sets what it does not;
#    the project file overrides both. Session sections in the global file are not used, and blite never writes it.
os.remove(cfg)
config = d + '/config'
os.makedirs(config + '/blite')
global_cfg = config + '/blite/blite.cfg'
global_text = ('# mine\n[settings]\ntab_width = 5\nruler = 30\ntheme = dark\ncolors = 16\n'
               '[session]\nversion = 2\ncurrent = "/tmp/t_settings/sub/b.txt"\n[buffer]\npath = "/tmp/t_settings/sub/b.txt"\n')
open(global_cfg, 'w').write(global_text)
GLOBAL = {'XDG_CONFIG_HOME': config}
start([], cwd=d + '/sub', env=GLOBAL)
print('8 global, no files:', e.status().strip()[:40])
e.send(alt('x')); e.wait_exit()
start(['eight.txt'], cwd=d + '/sub', env=GLOBAL)
report('8 global', 'eight.txt', ['\t', 'x'])
start(['nine.txt'], cwd=d + '/sub', env=dict(GLOBAL, BLITE_FLAGS='--ruler=40 --no-use-tabs'))
report('8 + BLITE_FLAGS', 'nine.txt', ['\t', 'x'])
open(cfg, 'w').write('[settings]\nruler = 50\ntheme = light\n')
start(['ten.txt'], cwd=d + '/sub', env=dict(GLOBAL, BLITE_FLAGS='--ruler=40'))
report('8 + project', 'ten.txt', ['\t', 'x'])
print('8 global file unchanged:', open(global_cfg).read() == global_text)

# 9. A bad global setting is reported under the global file's name.
open(global_cfg, 'w').write('[settings]\nruler = wide\n')
os.remove(cfg)
start(['eleven.txt'], cwd=d + '/sub', env=GLOBAL, cols=150)
print('9', re.sub(r'\s{3,}.*$', '', e.status().strip()).replace(d, 'D'))
e.send(alt('x')); e.wait_exit()

# 10. [startup] in the global file: files opened at every start, after the command line's files or the session's buffers,
#     without taking the current window. "~" is the home folder; missing files, relative paths and unknown keys are reported,
#     and [startup] in a project file is not read.
home = '/tmp/t_settings_home'                           # outside the project, as a real home folder would be
shutil.rmtree(home, ignore_errors=True)
os.makedirs(home + '/notes')
open(home + '/todo.md', 'w').write('- [ ] remember\n')
open(home + '/notes/a.md', 'w').write('a\n')
open(home + '/notes/b.md', 'w').write('b\n')
open(global_cfg, 'w').write('[startup]\nopen = "~/todo.md"\nopen = "~/notes/*.md"\nopen = "~/missing.md"\nopen = "notes/a.md"\n'
                            'file = "~/todo.md"\n')
open(cfg, 'w').write('[startup]\nopen = "~/todo.md"\n')
STARTUP = dict(GLOBAL, HOME=home)
e = None
start(['b.txt'], cwd=d + '/sub', env=STARTUP, cols=250)
print('10 with a file:', re.sub(r'\s{3,}UTF-8.*$', '', e.status().strip()).replace(d, 'D'))
print('10 current:', e.line(0).strip('═ '), '| buffers:', [
    m.group(1).strip() for line in (e.send(alt('b')) or e.screen.display)
    for m in [re.search(r'\d\)\s+(\S+)', line)] if m])
e.send('esc'); e.send(alt('x')); e.wait_exit()
open(cfg, 'w').write('')
start([], cwd=d + '/sub', env=STARTUP, cols=250)
e.send(alt('x')); e.wait_exit()
start([], cwd=d + '/sub', env=STARTUP, cols=250)
print('10 no session buffers, current:', e.line(0).strip('═ '))
e.send(alt('x')); e.wait_exit()
print('10 session paths:', [line for line in open(cfg).read().splitlines() if line.startswith('path')])
os.remove(cfg)
open(global_cfg, 'w').write('[startup]\nopen = "~/todo.md"\n')
start([], cwd=d + '/sub', env=STARTUP)
print('10 alone:', e.line(0).strip('═ '), '|', e.status().strip()[:20])
e.send(alt('x')); e.wait_exit()
open(global_cfg, 'w').write('[startup]\nopen = "~todo.md"\n')  # "~" before a name is not the home folder: a relative path
start([], cwd=d + '/sub', env=STARTUP, cols=120)
print('10 ~todo.md:', e.status().strip()[:80])
e.send(alt('x')); e.wait_exit()
shutil.rmtree(home, ignore_errors=True)

# 11. Options: both ways to give a value, the --no- forms, "--", and an error for a bad one, an old one or a missing value.
import subprocess
if os.path.exists(cfg):
    os.remove(cfg)
def option_error(args, flags=''):
    r = subprocess.run([os.environ.get('BL_BIN', 'blite')] + args, cwd=d, capture_output=True, text=True, stdin=subprocess.DEVNULL,
                       env=dict(os.environ, XDG_CONFIG_HOME='/tmp/blite-tests-no-config', BLITE_FLAGS=flags))
    return r.returncode, r.stderr.strip()
for args in (['--ruler'], ['--ruler=x'], ['--ruler', '10000'], ['--ruler='], ['--tab-width', '0'], ['--tab-width=99999999999'],
             ['--theme=zz'], ['--colors', '24'], ['--no-ruler'], ['--backups=no'], ['--no-readonly'], ['--rulers=5'],
             ['-b'], ['-T4'], ['--no-session'], ['--mono']):
    print('11', args, option_error(args))
print('11 BLITE_FLAGS', option_error([], '-T4'))
# -t is short for --tab-width: with a space or =, from the command line and BLITE_FLAGS; it needs a value as the long form does.
for args, flags in ((['-t', '4'], ''), (['-t=5'], ''), ([], '-t 6'), (['-t', '3'], '--tab-width=7')):
    start(args, env={'BLITE_FLAGS': flags}); print('11', args, repr(flags), f10('tab_width')); e.close()
for args in (['-t'], ['-t', '0'], ['-t=x'], ['-t4']):
    print('11', args, option_error(args))
for args, flags in ((['--ruler=20'], ''), (['--ruler', '30'], ''), (['--ruler=off'], '--ruler=20')):
    start(args, env={'BLITE_FLAGS': flags}); print('11', args, flags, f10('ruler')); e.close()
os.makedirs(d + '/sub', exist_ok=True)
start(['--use-tabs', '--tab-width=4', 'eleven.txt'], cwd=d + '/sub', env={'BLITE_FLAGS': '--no-use-tabs --no-auto-indent'})
print('11 tabs on, indent off:', typed_bytes('eleven.txt', ['\t', 'x', 'enter', 'y']))
start(['--', '-b']); print('11 --:', e.line(0).strip('═ ').replace(d, 'D')); e.close()

# 12. Comments after values, quoted strings and section names; "#" inside a word or a quoted string is not one.
def problems(text, keys=()):
    """Starts Blite with `text` as the project file and returns the status line's message."""
    open(cfg, 'w').write(text)
    start(['--no-restore', 'a.txt'], cols=250)
    return re.sub(r'\s{3,}UTF-8.*$', '', e.status().strip())
print('12', problems('[settings]  # mine\ntab_width = 7 # a = b\nruler = 33\t; tab before\ntheme = "dark" # quoted\n'
                     'use_tabs = no#x\ncolors = # nothing\nbackups = "no" x\n'))
print('12 still set:', f10('ruler'), '|', f10('theme')); e.close()
manual = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'manual', 'settings.md')
example = re.search(r'^    \[settings\]\n(    .*\n)+', open(manual).read(), re.M).group(0)
example = re.sub('^    ', '', example, flags=re.M)
assert '#' in example, example
print('12 manual example:', problems(example)[:40], '|', f10('ruler'), '|', f10('theme')); e.close()
# Saving with comments and trailing blanks after every value, as in the report: the setting applies, also to the settings file.
blanks = '[settings]\nstrip_trailing = yes     # remove them \t \nbackups = yes   # one   \n'
open(cfg, 'w').write(blanks)
if os.path.exists(cfg + '.bak'):
    os.remove(cfg + '.bak')                          # from test 7
start(['--no-restore', '.blite.cfg'])
e.send('end', 'enter', alt('w')); e.wait_status('Write successful.'); e.close()
assert open(cfg).read() == re.sub(r'[ \t]+\n', '\n', blanks).replace(']\n', ']\n\n'), open(cfg).read()
assert os.path.exists(cfg + '.bak')  # backups = yes was read, past its comment
print('12 trailing blanks removed')

# 13. --syntax-folder: a tree of nano syntax files that replaces built-in syntaxes of the same name. The last one that fits a file
# wins, as in nano; hidden folders, other files and links back up the tree do no harm. A project file may not set it.
os.remove(cfg)
tree = d + '/my syntaxes'
os.makedirs(tree + '/extra/deep'); os.makedirs(tree + '/.git'); os.makedirs(d + '/no syntaxes')
def syntax_file(path, name, pattern, color):
    open(tree + '/' + path, 'w').write('syntax "%s" "%s"\ncolor %s "word"\n' % (name, pattern, color))
syntax_file('c.nanorc', 'c', r'\.c$', 'red')
syntax_file('a-first.nanorc', 'first', r'\.zz$', 'red')
syntax_file('b-last.nanorc', 'last', r'\.zz$', 'red')
syntax_file('extra/deep/below.nanorc', 'below', r'\.below$', 'red')
syntax_file('.git/hidden.nanorc', 'hidden', r'\.hidden$', 'red')
syntax_file('notes.txt', 'notes', r'\.notes$', 'red')
os.symlink(tree, tree + '/extra/loop')
for name in ('t.c', 't.zz', 't.below', 't.hidden', 't.notes', 't.py'):
    open(d + '/' + name, 'w').write('int word;\n')
def colored(args, name, env=None):
    """The syntax on the status line, and whether "word" has another color than the ";" after it."""
    start(args + ['--no-restore', name], cols=160, env=env)
    syntax = e.status().split('for help.')[1].split('UTF-8')[0].strip() if 'for help.' in e.status() else e.status()
    row = e.screen.buffer[1]
    result = syntax, row[4].fg != row[8].fg
    e.close()
    return result
for name in ('t.c', 't.zz', 't.below', 't.hidden', 't.notes', 't.py'):
    print('13', name, colored([], name), colored(['--syntax-folder', tree], name))
open(d + '/r.c', 'w').write('int main(void)\n{\n}\n')
start(['--syntax-folder', tree, '--no-restore', 'r.c']); e.send(ctrl('g'))
assert any('1  main(void) → int' in line for line in e.screen.display), e.screen.display
e.close(); print('13 Go to routine: ok')
for args in (['--syntax-folder'], ['--syntax-folder='], ['--syntax-folder', '/no/such'], ['--syntax-folder', 'two.txt']):
    print('13', args, option_error(args))
start(['--syntax-folder', d + '/no syntaxes', '--no-restore', 't.c']); print('13 no files:', e.status().split('.  ')[0].replace(d, 'D')); e.close()
def check(args, flags=''):
    r = subprocess.run([os.environ.get('BL_BIN', 'blite')] + args, cwd=d, capture_output=True, text=True,
                       env=dict(os.environ, XDG_CONFIG_HOME='/tmp/blite-tests-no-config', BLITE_FLAGS=flags))
    return int(r.stdout.splitlines()[-1].split()[0]), r.returncode, r.stdout.splitlines()[:-1]
plain = check(['--check-syntax'])[0]
print('13 check, more syntaxes:', check(['--check-syntax', '--syntax-folder', tree])[0] - plain,
      check(['--syntax-folder', tree, '--check-syntax'])[0] - plain)
# The report says what the folder adds and replaces.
def report(files):
    folder = d + '/report 13'; shutil.rmtree(folder, ignore_errors=True); os.makedirs(folder)
    for name, text in files.items(): open(folder + '/' + name, 'w').write(text)
    number, code, lines = check(['--syntax-folder', folder, '--check-syntax'])
    print('13 report:', number - plain, code, [line.replace(d, 'D') for line in lines])
assert check(['--check-syntax'])[2] == []
report({'python.nanorc': 'syntax python "\\.py$"\ncolor red "x"\n'})
report({'a.nanorc': 'syntax python "\\.py$"\nsyntax c "\\.c$"\nsyntax new13 "\\.n13$"\n', 'b.nanorc': 'syntax python "\\.pyw$"\n'})
report({'new.nanorc': 'syntax new13 "\\.n13$"\n'})
report({'many.nanorc': ''.join('syntax %s "x"\n' % n for n in 'python c csharp html css json xml sh java'.split())})
report({'bad.nanorc': 'syntax python "\\.py$"\ncolor red "(unclosed"\n'})
report({'readme.txt': 'no syntax files here'})
config = d + '/config13'; os.makedirs(config + '/blite')
def with_global(value, args=()):
    open(config + '/blite/blite.cfg', 'w').write('[settings]\nsyntax_folder = %s\n' % value)
    return colored(list(args), 't.zz', env={'XDG_CONFIG_HOME': config})
print('13 global:', with_global('"%s"' % tree), '| off on the command line:', with_global('"%s"' % tree, ['--syntax-folder=off']))
print('13 global off:', with_global('off'))
for value in ('"my syntaxes"', '/no/such'):
    print('13 global', value, with_global(value)[0].replace(d, 'D')[:130].strip())
open(cfg, 'w').write('[settings]\nsyntax_folder = "%s"\n' % tree)
print('13 project:', colored([], 't.zz')[0][:100].strip()); os.remove(cfg)
# 14. The home page is in --help, --version and the Alt+H help.
for option in '--help', '--version':
    r = subprocess.run([os.environ.get('BL_BIN', 'blite'), option], capture_output=True, text=True)
    print('14', option, r.returncode, r.stdout.splitlines()[-1])
start(['--no-restore', 't.c']); e.send(alt('h'), 'enter', 'end'); print('14 Alt+H:', [l.strip(' │║') for l in e.screen.display if 'Home page' in l]); e.close()

# 15. --line-ending and line_ending = lf | crlf | cr: what a new file gets, and a file without any line ending (also one line with
#     none); a file with line endings keeps its own. The project file overrides BLITE_FLAGS, the command line both; bad values
#     are reported.
def saved_with(args, name, data=None, cfg_text=None, flags=''):
    path = d + '/' + name
    if os.path.exists(path): os.remove(path)
    if data is not None: open(path, 'wb').write(data)
    if cfg_text is not None: open(cfg, 'w').write(cfg_text)
    start(['--no-restore', '--no-backups'] + args + [name], env={'BLITE_FLAGS': flags})
    e.send('cpgdn', 'end', 'enter'); e.type('x'); e.send(alt('w')); e.wait_status('Write'); e.close()
    if cfg_text is not None: os.remove(cfg)
    return open(path, 'rb').read()
print('15 default:', saved_with([], 'n.txt'))
for kind in ('crlf', 'cr', 'lf', 'CRLF'):
    print('15 --line-ending', kind + ':', saved_with(['--line-ending', kind], 'n.txt'), saved_with(['--line-ending=' + kind], 'o.txt', b'one'))
print('15 a file with endings keeps them:', saved_with(['--line-ending', 'crlf'], 'p.txt', b'a\nb\n'))
print('15 project file:', saved_with([], 'n.txt', cfg_text='[settings]\nline_ending = crlf\n'),
      '| over BLITE_FLAGS:', saved_with([], 'n.txt', cfg_text='[settings]\nline_ending = cr\n', flags='--line-ending crlf'),
      '| command line over both:', saved_with(['--line-ending', 'lf'], 'n.txt', cfg_text='[settings]\nline_ending = cr\n',
                                               flags='--line-ending crlf'))
open(cfg, 'w').write('[settings]\nline_ending = dos\n'); start(['--no-restore', 'n.txt'])
print('15 bad value:', re.sub(r'\s{3,}.*$', '', e.status().strip()).replace(d, 'D')); e.close(); os.remove(cfg)
r = subprocess.run([os.environ.get('BL_BIN', 'blite'), '--line-ending', 'mac'], capture_output=True, text=True)
print('15 bad option:', r.returncode, r.stderr.strip())
