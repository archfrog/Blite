from harness import *
import os, re, shutil
d = suite_folder(); os.makedirs(d)
open(d+'/u.txt','wb').write('æøå line one\r\n    indented: 日本\r\nthird\r\n'.encode())
open(d+'/l1.txt','wb').write(b'caf\xe9 latin1\n')
e = Ed(['--no-backups','u.txt','l1.txt'], cwd=d)
# autoindent on Enter
e.send('down','end','enter'); e.type('next')
assert e.line(3) == '    next', repr(e.line(3))
# Backspace at col 0 of 'third' (line 5) joins
e.send('down','home','bksp'); print('join:', repr(e.line(4)))
# keystroke macro: F7, type, Home, Down, F7 ; F8 twice
e.send('cpgup','f7'); e.type('>'); e.send('home','down','f7')
e.send('f8','f8'); print([e.line(i) for i in range(1,5)])
# Ctrl-R repeat 3 times 'down'
e.send('cpgup', ctrl('r')); e.type('3'); e.send('down'); print('repeat ->', e.cursor())
# bracketed paste with newlines keeps indentation verbatim
e.send('cpgdn','end'); e.type('\x1b[200~\n  pasted\n    more\x1b[201~')
print('paste:', [e.line(i) for i in range(4,8)])
# Ctrl-K delete to BOL
e.send('cpgup','right','right','right', ctrl('k')); print('C-k:', repr(e.line(1)))
# word delete
e.send(K['abksp']); print('M-Bksp:', repr(e.line(1)))
# Home Home Home / End End End
e.send('pgdn','end','end','end'); print('EEE', e.cursor(), e.status()[-30:])
e.send('home','home','home'); print('HHH', e.cursor())
e.send(alt('w'))
print(repr(open(d+'/u.txt','rb').read()))
e.send(alt('n')); e.send('end'); e.type('!'); e.send(alt('w'))
print(repr(open(d+'/l1.txt','rb').read()))
e.send(alt('f')); print(e.status())
# help
e.send(alt('h')); print('help:', [l.strip(' \u2550\u2554\u2557') for l in e.screen.display if 'Help Menu' in l]); e.send('esc')
# file completion in Alt-E
e.send(alt('e')); e.type('u'); e.send('tab'); print('complete:', e.status()); e.send('esc')
e.send(alt('x')); print('exit', e.wait_exit())
# vertical ruler (--ruler 10): column 10 gets the ruler's background, text keeps its syntax color, also below the end of the file;
# a column block is drawn over it; F10 ruler moves and removes it; a bad --ruler is reported
open(d+'/r.c','w').write('int main(void) /* comment */\n{\n}\n')
e = Ed(['--colors','256','--ruler','10','--no-highlight-line','--no-restore','r.c'], cwd=d, cols=60, rows=10)
def cells(y, xs): return [(e.screen.buffer[y][x].data, e.screen.buffer[y][x].fg, e.screen.buffer[y][x].bg) for x in xs]
print('ruler:', cells(1, (8, 9, 10)), cells(6, (9,)))
e.send(alt('c'), 'down', *['right'] * 12); print('ruler+block:', cells(1, (9,)), cells(2, (9,)), cells(3, (9,))); e.send(alt('c'))
e.send('f10'); e.type('ruler 20\r'); print(e.status()[:30], cells(1, (9, 19)))
e.send('f10'); e.type('ruler off\r'); print(e.status()[:30], cells(1, (19,)))
e.send(alt('x')); print('exit', e.wait_exit())
e = Ed(['--ruler','x','--no-restore'], cwd=d); print(e.line(0))
# C and C# directives: the "#" is red and the name is as a keyword; the rest is colored as other code, also on a macro's next lines;
# a "#" in a comment is part of it.
def directives(name, text):
    global e, at
    open(d+'/'+name,'w').write(text)
    e = Ed(['--colors','256','--no-highlight-line','--no-restore',name], cwd=d, cols=40, rows=14); at = lambda y, x: e.screen.buffer[y][x].fg
directives('p.c', '#include <a.h>\n  # define M(a) \\\n  (int)a\n#if 10 // x\n/*\n# no\n*/\nint M;\nreturn;\n#elifdef M\n#other\n')
red, plain, number, comment, type_color, string, keyword = at(1, 0), at(8, 4), at(4, 4), at(5, 0), at(8, 0), at(1, 9), at(9, 0)
assert len({red, plain, number, comment, type_color, string, keyword}) == 7 and at(2, 2) == at(4, 0) == at(11, 0) == red
assert at(1, 1) == at(1, 7) == at(2, 4) == at(2, 9) == at(4, 1) == at(10, 1) == at(10, 7) == keyword and at(2, 11) == at(2, 16) == at(11, 1) == plain
assert at(3, 3) == type_color and at(4, 7) == at(6, 0) == at(6, 2) == comment; e.close()
directives('p.cs', '#region Names\n  #if DEBUG // x\n#endregion\n/*\n#if no\n*/\nint M;\nreturn;\n#nullable enable\n')
red, plain, comment, keyword = at(1, 0), at(7, 4), at(4, 0), at(8, 0)
assert len({red, plain, comment, keyword}) == 4 and at(2, 2) == at(3, 0) == at(9, 0) == red and at(5, 0) == at(5, 1) == at(2, 12) == comment
assert at(1, 1) == at(1, 6) == at(2, 3) == at(3, 9) == at(9, 1) == keyword and at(1, 8) == comment and at(2, 6) == at(9, 10) == plain
e.close()
# The text of #region, #endregion, #error and #warning is no code: all of it has the color of a comment, and it starts none.
directives('r.cs', '#region if "a" /* 10\nint M; // x\n  # endregion for \'b\' int\n#error do // it\n#warning is null\n#pragma warning disable 10\nreturn 10;\n')
comment = at(2, 7); assert comment != at(2, 0) != at(2, 4) == at(6, 16) and at(6, 24) == at(7, 7) != comment
for y, name_end, end in (1, 7, 20), (3, 13, 25), (4, 6, 15), (5, 8, 16):
    assert all(at(y, x) == comment for x in range(name_end + 1, end) if e.line(y)[x] != ' ') and at(y, name_end - 1) == at(7, 0), e.line(y)
e.close()
# The same for #error and #warning in C, also on the next lines after a "\\".
directives('e.c', '#error do 10 "a" if\nint M; // x\n#warning int \\\n  if 10 \\\n  for\nint M;\n#error\nint M;\n#error \nint M;\n#pragma warning 10\n')
comment = at(2, 7); assert comment != at(2, 0) == at(6, 0) == at(8, 0) == at(10, 0) and at(2, 4) == at(6, 4) == at(11, 8) != comment != at(11, 16)
for y, begin, end in (1, 7, 19), (3, 9, 14), (4, 2, 9), (5, 2, 5):
    assert all(at(y, x) == comment for x in range(begin, end) if e.line(y)[x] != ' '), e.line(y)
print('directives ok'); e.close()
# C# keywords in three colors, all different from each other and from types, numbers, strings, comments and plain text, at 16 and 256
# colors; not inside strings, comments or longer words. Each line is followed by a mask: one letter per kind of color.
csharp = [
    ('public static int N { get; }',              'dddddd dddddd ttt . . ddd. .'),
    ('if (a is null) return new T();',            'ss .. ee llll. ssssss eee ....'),
    ('var q = from x in y where x > 1 select x;', 'ttt . . eeee . ss . eeeee . . l eeeeee ..'),
    ('s = "public new if"; // public new if',     '. . +++++++++++++++. ################'),
    ('newest = publicity;',                       '...... . ..........'),
]
assert all(len(text) == len(mask) for text, mask in csharp)
open(d+'/k.cs','w').write(''.join(text + '\n' for text, mask in csharp))
for options in (['--colors','16'], ['--colors','256'], ['--colors','16','--theme','dark'], ['--colors','256','--theme','dark'],
                ['--colors','256','--theme','light']):
    e = Ed(options + ['--no-restore','k.cs'], cwd=d, cols=60, rows=12)
    kinds = {}
    for y, (text, mask) in enumerate(csharp):
        for x, (character, kind) in enumerate(zip(text, mask)):
            if character != ' ' and kind != ' ':
                cell = e.screen.buffer[y + 1][x]; kinds.setdefault(kind, set()).add((cell.fg, cell.bold))
    assert all(len(colors) == 1 for colors in kinds.values()), (options, kinds)
    assert len(set.union(*kinds.values())) == len(kinds) == 8, (options, kinds)
    e.close()

# The executable needs no other files for its syntaxes: one from each source, with a copy of it in a folder of its own.
os.makedirs(d+'/alone', exist_ok=True); original = os.environ.get('BL_BIN'); assert original
shutil.copy(original, d+'/alone/blite'); os.chmod(d+'/alone/blite', 0o755); os.environ['BL_BIN'] = d+'/alone/blite'
for name, syntax in {'a.cs': 'C#', 'a.lua': 'Lua', 'a.adb': 'Ada', 'a.kt': 'Kotlin'}.items():
    open(d+'/'+name,'w').write('x\n'); e = Ed(['--no-restore', name], cwd=d, cols=160, rows=8)
    assert e.status().split('Alt+H=Help')[1].split('UTF-8')[0].strip() == syntax, (name, e.status()); e.close()
os.environ['BL_BIN'] = original

# Files known from the more-syntax folder, also where one pattern there is more general than another ("nginx.conf" and "x.conf");
# and files that it must not take.
for name, syntax in {'Cargo.toml': 'TOML', 'Dockerfile': 'Dockerfile', 'a.kt': 'Kotlin', 'nginx.conf': 'Nginx', 'x.conf': 'Conf', 'a.csv': 'CSV',
                     'COMMIT_EDITMSG': 'Git commit', '.env': '.env', '.zshenv': 'Zsh', 'a.rst': 'reStructuredText', 'a.mdx': 'Markdown',
                     'a.cs': 'C#', 'a.py': 'Python', 'a.ino': 'C', 'a.ts': 'TypeScript', 'a.d.mts': 'TypeScript', 'a.tsx': 'TSX', 'a.js': 'JavaScript'}.items():
    open(d+'/'+name,'w').write('x\n'); e = Ed(['--no-restore', name], cwd=d, cols=160, rows=8)
    assert e.status().split('Alt+H=Help')[1].split('UTF-8')[0].strip() == syntax, (name, e.status()); e.close()
os.makedirs(d+'/bible cls', exist_ok=True); open(d+'/bible cls/notes.txt','w').write('x\n')
e = Ed(['--no-restore', 'bible cls/notes.txt'], cwd=d, cols=160, rows=8); assert e.status().split('Alt+H=Help')[1].split()[0] == 'UTF-8', e.status(); e.close()

# Those that share their file name ending with another language are chosen by name.
e = Ed(['--no-restore', 'a.cs'], cwd=d, cols=160, rows=8)
for name, title in {'Salt': 'Salt', 'EXPECT': 'Expect', 'Mutt': 'Mutt'}.items():
    e.send('f10'); e.type('syntax ' + name); e.send('enter'); assert e.status().split('UTF-8')[0].split()[-1] == title, (name, e.status())
e.close()

# TypeScript: strings, template strings, regular expressions and comments that hold each other's delimiters. The masks are as for C#,
# with "i" for the code in template strings.
typescript = [
    ("import type { A } from './a'; // don't",        "dddddd tttt . . . dddd +++++. ## #####"),
    ("abstract class Foo extends Bar { }",            "dddddddd ttttt ... ddddddd ... . ."),
    ("  readonly a?: string = 'it\\'s'; // x",        "  dddddddd ... tttttt . +++++++. ## #"),
    ("f(); /* don't */ g('a', \"//no\"); // x",       ".... ## ##### ## ..+++. ++++++.. ## #"),
    ("s.replace(/[\"'`/]/g, 'x').split(/\\//); // x", "..........+++++++++. +++........++++.. ## #"),
    ("n = a / b / c; m.delete(m.default); // x",      ". . . . . . .. .................... ## #"),
    ("u = `https://${host}/${f({ a: 1 })}`; // x",    ". . +++++++++iiiiiii+iiiii ii i iii+. ## #"),
    ("t = `one//two ${x}",                            ". . +++++++++ iiii"),
    ("  don't /* three */ https://${y}/ if",          "  +++++ ++ +++++ ++ ++++++++iiii+ ++"),
    ("four`; if (x instanceof Y) return 1; // x",     "+++++. ss .. eeeeeeeeee .. ssssss l. ## #"),
    ("/** It's a `code` and ${not} a \"string",       "### #### # ###### ### ###### # #######"),
    (" */ const x = y as unknown;",                   " ## ddddd . . . ee ttttttt."),
]
assert all(len(text) == len(mask) for text, mask in typescript), [text for text, mask in typescript if len(text) != len(mask)]
open(d+'/k.ts','w').write(''.join(text + '\n' for text, mask in typescript))
e = Ed(['--colors','256','--no-restore','k.ts'], cwd=d, cols=70, rows=20); kinds = {}
for y, (text, mask) in enumerate(typescript):
    for x, (character, kind) in enumerate(zip(text, mask)):
        if character != ' ':
            kinds.setdefault(kind, set()).add(e.screen.buffer[y + 1][x].fg)
            assert len(kinds[kind]) == 1, (text, x, character, kind, kinds)
assert kinds['i'] == kinds['l'] and len(set.union(*kinds.values())) == len(kinds) - 1, kinds
e.close()
# Its routines: declarations, methods and functions in constants, but no calls.
open(d+'/r.ts','w').write("""export class Shape<T> {
  constructor(
    private a: number) { }
  get size(): number { return 1; }
  async load(cb: (x: T) => void): Promise<void> {
    while (a(b)) { call(b ? c(d) : {}); }
    on('x', (e): void => {
    }); } }
interface One { }
export const add = (a: number): number => a;
const limit = 5, other = call(1);
export default async function* generate() { }
""")
# The routine list's hint is whole at 80 columns.
e = Ed(['--no-restore','r.ts'], cwd=d, cols=80, rows=24); e.send(ctrl('g')); assert e.status().endswith('Esc=cancel'), e.status(); e.close()
e = Ed(['--no-restore','r.ts'], cwd=d, cols=100, rows=30); e.send(ctrl('g'))
found = [int(m.group(1)) for m in (re.search(r'║ +(\d+)  \S', line) for line in e.screen.display) if m]
assert found == [1, 2, 4, 5, 9, 10, 12], (found, e.text())
# The line numbers are as wide as the largest one: two digits here, four below.
def routine_items():
    return [l[l.index('║') + 1:l.rindex('║')].rstrip() for l in e.screen.display if re.search(r'║ +\d+  \S', l)]
items = routine_items(); assert items[0].startswith('  1  export') and items[-1].startswith(' 12  generate()'), items; e.close()
open(d+'/long.py','w').write('def first():\n    pass\n' + '\n' * 1497 + 'def last():\n    pass\n')
e = Ed(['--no-restore','long.py'], cwd=d, cols=80, rows=24); e.send(ctrl('g'))
assert routine_items() == ['    1  first()', ' 1500  last()'], routine_items(); e.close()

# The routine list shows the name first, then the parameters and " -> " with the type returned, without modifiers; a line that
# can't be split cleanly is shown as it is.
layouts = {
    'l.c': 'static int helper(int value, const char *name)\n{\n}\nEditorWindow *command_window(const Editor *editor)\n{\n}\n'
           'unsigned long long counter(struct list *items)\n{\n}\nstatic void finish(void)\n{\n}\n'
           'BLITE_API int exported(void)\n{\n}\n'
           'static void (*handler(int sig))(int)\n{\n}\nauto later(int x) -> std::vector<int>\n{\n}\n'
           'int many(int a,\n         int b)\n{\n}\nsize_t Stack::size() const\n{\n}\nStack::Stack(int n) : n_(n)\n{\n}\n'
           'const char *name_of(int x)\n{\n}\nint plain(void) /* a comment */\n{\n}\nint other(void) // a comment\n{\n}\n',
    'l.cs': 'class C\n{\n    public static async Task<int> LoadAsync(string path)\n    {\n    }\n'
            '    public T Get<T>(int id) where T : class\n    {\n    }\n    public C(int x) : base(x)\n    {\n    }\n}\n',
    'l.php': '<?php\nclass User {\n    public function find($id): ?User {\n    }\n    public static function make() {\n    }\n}\n',
    'l.py': 'def first(x):\n    pass\nasync def second(a, b) -> int:\n    pass\nclass Foo(Base):\n    pass\n',
    'l.go': 'func Name(x int) error {\n}\nfunc (r *T) Method() (int, error) {\n}\nfunc main() {\n}\n',
    'l.md': '# Title\n## A heading (with parentheses)\n',
    # Typedefs and prototypes (in module scope), but not the constants of an enum, nor what is in a body.
    'l.h': 'typedef struct Editor Editor;\ntypedef int (*Handler)(int sig);\ntypedef char Name[32];\n'
           'typedef struct { int x; } Point;\ntypedef enum Answer\n{\n    ANSWER_YES,\n    ANSWER_NO = 2,\n} Answer;\n'
           'Editor *editor_new(void);\nvoid editor_free(Editor *self); /* frees it */\nconst char *name_of(int x);\n'
           'void body(void)\n{\n    Stack s(10);\n    int x = call(1);\n}\n'
           'class Shape\n{\n    virtual double area() const = 0;\n};\n',
}
for name, text in layouts.items():
    open(d + '/' + name, 'w').write(text)
    e = Ed(['--no-restore', name], cwd=d, cols=100, rows=30); e.send(ctrl('g'))
    print('routines of', name + ':', routine_items()); e.close()

# The name is a little brighter than the rest; the text typed filters the list by the names holding it, ignoring case, and is
# shown in the bottom of the frame and as a search match in the names. The list keeps its size; a text that nothing holds
# leaves it empty, Enter then does nothing, and Backspace brings the routines back. The title shows the filter too, and the
# hint has Bksp=unfilter in place of what typing does.
def frame_bottom(): return next(l for l in e.screen.display if '╚' in l).strip()
def box_rows(): return sum(1 for l in e.screen.display if l.count('║') == 2)
def cells_of(word):
    """The cells of `word` in the popup (not in the text behind it)."""
    row = next(y for y, l in enumerate(e.screen.display) if l.count('║') == 2 and word in l[l.index('║'):])
    x = e.screen.display[row].index(word, e.screen.display[row].index('║'))
    return [e.screen.buffer[row][x + i] for i in range(len(word))]
open(d + '/f.c', 'w').write(''.join('int %s(void)\n{\n}\n' % n for n in
                                    ('command_window', 'command_document', 'command_text_rows', 'foo_bar_baz', 'baz_init')))
e = Ed(['--colors', '256', '--no-restore', 'f.c'], cwd=d, cols=100, rows=30)
e.send('cpgdn'); e.send(ctrl('g'))  # baz_init selected
size = (box_rows(), len(frame_bottom()))
name, params = cells_of('command_window'), cells_of('(void)')
print('name brighter:', {(c.fg, c.bold) for c in name} != {(c.fg, c.bold) for c in params[1:5]}, {c.bold for c in name})
e.send('B', 'a', 'Z'); print('typed BaZ:', routine_items(), '|', frame_bottom(), '|', (lambda l: l[l.index('╔'):l.index('╗')].strip(' ═╔'))(next(l for l in e.screen.display if '╔' in l)))
print('  hint:', e.screen.display[-1].strip()); match = cells_of('foo_bar_baz')[8:]; print('  the match is colored as search matches:', {(c.fg, c.bg) for c in match})
e.send('x'); print('typed x too:', routine_items(), '|', frame_bottom(), '| same size:', size == (box_rows(), len(frame_bottom())))
e.send('enter'); print('  Enter with none left: list still open:', '╚' in ''.join(e.screen.display))
e.send('bksp'); print('Backspace:', routine_items(), '|', frame_bottom())
e.send('bksp', 'bksp', 'bksp'); print('all back:', len(routine_items()) == 5, '| bottom:', frame_bottom()[:3])
e.send('_', 'd'); print('typed _d:', routine_items())
e.send('enter'); print('  Enter goes to line', e.status().split('Line:')[1].split()[0])
e.close()
# The modifiers in brackets are quieter: in the line numbers' color.
open(d + '/g.c', 'w').write('int first(void)\n{\n}\nstatic int helper(void)\n{\n}\n')
e = Ed(['--colors', '256', '--no-restore', 'g.c'], cwd=d, cols=100, rows=30); e.send(ctrl('g'))
tags, number = cells_of('[static]'), cells_of('4  helper')[0]
same = {(c.fg, c.bg) for c in tags} == {(number.fg, number.bg)}
print('modifiers:', routine_items()[-1].strip(), "| in the line numbers' color:", same)
e.close()
for theme in ('brief', 'dark', 'light', 'mono'):
    for colors in ('16', '256'):
        e = Ed(['--theme', theme, '--colors', colors, '--no-restore', 'f.c'], cwd=d, cols=100, rows=30)
        e.send('cpgdn'); e.send(ctrl('g'))
        name, text = cells_of('command_window')[0], cells_of('command_document(void) →')[-1]
        print('routine name', theme, colors + ':', name.fg, name.bg, 'bold' if name.bold else '', '| text:', text.fg, text.bg)
        e.close()

# Python strings: only the strings are colored as such, not the text between two of them. Each line is followed by a mask with "s"
# under the characters of strings.
python = [
    ('foo = "bar" + os.sep + "biz"',
     '      sssss            sssss'),
    ("x = 'for r' + os.sep + 'c'",
     "    sssssss            sss"),
    ('x = "a b" + os.sep + "c"',
     '    sssss            sss'),
    ('x = r"a" + os.sep + f\'b\' + Rb"c" + os.sep',
     '    ssss            ssss   sssss         '),
    ('x = "it\'s" + os.sep + \'say "q"\' + os.sep',
     '    ssssss            sssssssss         '),
    ('x = "a\\"b" + os.sep + ""',
     '    ssssss            ss'),
    ('x = """it\'s""" + os.sep + \'b\'',
     '    ssssssssss            sss'),
    ('r"""multi "a" + os.sep',
     'ssssssssssssssssssssss'),
    ('end""" + os.sep + "x"',
     'ssssss            sss')]
open(d+'/strings.py','w').write(''.join(text + '\n' for text, _ in python))
e = Ed(['--colors','256','--no-restore','strings.py'], cwd=d, cols=60, rows=14)
string_color = e.screen.buffer[1][6].fg
for y, (text, mask) in enumerate(python, 1):
    row = e.screen.buffer[y]
    assert ''.join(row[x].data for x in range(len(text))) == text, e.line(y)
    colored = ''.join('s' if row[x].fg == string_color else ' ' for x in range(len(text)))
    assert colored == mask, (text, colored, mask)
e.close(); print('python strings: ok')
# Alt+Z starts the shell in the folder of the current file (by the name it has, also through a link); in Blite's own folder for a
# buffer without a file, or when the file's folder cannot be entered. Blite's own folder does not change.
s = d + '/shell'; shutil.rmtree(s, ignore_errors=True)
for folder in ('start', 'a b/c', 'gone'): os.makedirs(s + '/' + folder)
for name in ('start/one.c', 'a b/c/two.c', 'gone/three.c'): open(s + '/' + name, 'w').write('x\n')
os.symlink(s + '/a b', s + '/link')
open(s + '/sh', 'w').write('#!/bin/sh\necho "$PWD|$(pwd -P)" >> "%s/log"\n' % s); os.chmod(s + '/sh', 0o755)
Z = alt('z')
def shell_folders(args, *keys):
    open(s + '/log', 'w').close()
    e = Ed(['--no-restore'] + args, cwd=s + '/start', env={'SHELL': s + '/sh', 'PWD': s + '/start'})
    for key in keys:
        if callable(key):
            key()
            continue
        runs = open(s + '/log').read().count('\n'); e.send(key)
        if key == Z:
            end = time.time() + 10  # the shell may be slow to start; then Blite draws its screen again
            while open(s + '/log').read().count('\n') == runs and time.time() < end: e.pump(0.02)
            e.settle(0.3)
    assert 'Line:' in e.status(), e.status()
    e.close()
    return open(s + '/log').read().replace(s, 'S').split('\n')[:-1]
print('shell:', shell_folders(['one.c', '../a b/c/two.c'], Z, alt('n'), Z, alt('n'), Z))
print('shell, link:', shell_folders(['../link/c/two.c'], Z))
print('shell, no file:', shell_folders([], Z))
print('shell, folder gone:', shell_folders(['../gone/three.c'], lambda: shutil.rmtree(s + '/gone'), Z))
os.chmod(s + '/a b/c', 0o600)
print('shell, no access:', shell_folders(['../a b/c/two.c'], Z)); os.chmod(s + '/a b/c', 0o755)

# F10 run: the command runs with $SHELL -ic (/bin/sh here) in Blite's current folder, and what it writes (standard error too) goes
# into a new, read-only buffer without a file, called "(run: COMMAND)", which the next run uses again while it is read-only; the
# status line tells how it ended. No output, no buffer. Ctrl+C stops the command and not Blite; output that is not UTF-8 is
# Latin-1, as in a file; an open file the command changes is read again.
r = d + '/run'; shutil.rmtree(r, ignore_errors=True); os.makedirs(r + '/sub')
open(r + '/sub/a.txt', 'w').write('text\n')
e = Ed(['--no-restore', 'sub/a.txt'], cwd=r, cols=120, rows=16)
def message(): return re.split(r'\s{2,}(?:Alt\+H=Help|UTF-8|Latin-1)\b', e.status())[0].strip()
def run(command):
    e.send('f10'); e.type('run' + (' ' + command if command else '')); e.send('enter')
    return message(), [e.line(i).rstrip() for i in range(1, 4)]
print('run:', run('printf "one\\ntwo æøå\\n"; echo err >&2; exit 3'))
e.type('x'); print('run, read-only:', repr(e.line(0).strip('═ ')), message(), ' RO ' in e.status())
print('run:', run('true'))
print('run:', run(''))
print('run:', run('pwd'))
# RUN-THRASHES-CONSOLE: run stays on Blite's alternate screen, cleared, so that its output doesn't end up on the normal screen,
# which the terminal shows again when Blite ends; Alt+Z's shell goes to the normal screen, where the user's session is.
mark = len(e.output); run('echo on the screen'); raw = e.output[mark:]
print('run, alternate screen kept:', b'\x1b[?1049l' not in raw, b'\x1b[H\x1b[2Jon the screen' in raw.replace(b'Running echo on the screen (Ctrl+C stops it)\r\n', b''))
shell = Ed(['--no-restore'], cwd=r, env={'SHELL': s + '/sh'}); mark = len(shell.output); shell.send(Z); shell.pump(0.5)
print('Alt+Z, normal screen:', b'\x1b[?1049l' in shell.output[mark:], 'Line:' in shell.status()); shell.close()
e.send('f10'); e.type('run echo start; sleep 30; echo never'); e.send('enter'); e.pump(0.5); e.send('\x03')
e.wait_status('stopped'); print('run, Ctrl+C:', message(), e.line(1).rstrip())
# Octal escapes: /bin/sh can be dash (Debian, Ubuntu), whose printf has no \x.
print('run, Latin-1:', run('printf "\\346\\370\\n"'), 'Latin-1' in e.status())
e.send(alt('e')); e.type('sub/a.txt'); e.send('enter')
print('run, reloaded:', run('echo changed > sub/a.txt')[0], e.line(1).rstrip())
def buffers():
    e.send(alt('b')); names = [l.strip('║ ') for l in e.screen.display if ') ' in l and '║' in l]; e.send('esc'); return names
print('run, buffers:', buffers())
run('echo again'); e.send('f10'); e.type('read_only off'); e.send('enter'); run('echo another')
print('run, kept when writable:', buffers())
e.send(alt('x')); e.wait_exit(); print('run: exit without questions')

# F10 run with the user's bash as an interactive shell (-i +m -c): it reads ~/.bashrc, so the user's aliases and variables are
# there, as at the prompt (Mikael's choice). Ctrl+Z does nothing, as with /bin/sh -c; Ctrl+C stops a command, and bash's exit
# status for it, 130, is "stopped".
bash = shutil.which('bash')
h = r + '/home'; os.makedirs(h, exist_ok=True)
open(h + '/.bashrc', 'w').write('[[ $- != *i* ]] && return\nalias hello="echo hello from bashrc"\nexport FROM_BASHRC=yes\n')
e = Ed(['--no-restore', 'sub/a.txt'], cwd=r, cols=120, rows=16, env={'SHELL': bash, 'HOME': h})
print('run, bash:', run('hello; echo "$FROM_BASHRC"; exit 4'))
e.send('f10'); e.type('run echo start; sleep 2; echo after'); e.send('enter'); e.pump(0.5); e.send('\x1a')
e.wait_status('Exit status'); print('run, bash, Ctrl+Z:', message(), [e.line(i).rstrip() for i in range(1, 3)])
def running_under_blite(name):
    """True if a program called `name` runs under Blite (/proc): Ctrl+C before it starts reaches only bash, which ignores it."""
    processes = {}
    for entry in os.listdir('/proc'):
        if not entry.isdigit():
            continue
        try:
            head, tail = open('/proc/%s/stat' % entry).read().rsplit(')', 1)
        except OSError:
            continue  # one that has just ended
        processes[int(entry)] = (head.split('(', 1)[1], int(tail.split()[1]))
    for command, parent in processes.values():
        if command != name:
            continue
        while parent in processes and parent != e.pid:
            parent = processes[parent][1]
        if parent == e.pid:
            return True
    return False
e.send('f10'); e.type('run sleep 30'); e.send('enter')
e.wait_screen(lambda _: running_under_blite('sleep'), 'sleep running'); e.send('\x03')
# bash 5.3 writes a line break for it and 5.2 on CI's ARM64 runner nothing ("..., and there is no output."), so only the start.
e.wait_status('stopped'); print('run, bash, Ctrl+C:', message().startswith('The command was stopped'))
e.send(alt('x')); e.wait_exit(); print('run, bash: exit without questions')
# Ctrl+Z while bash still reads ~/.bashrc stops nothing: the terminal's suspend key is off while a command runs. (It stopped a
# program the .bashrc ran, and bash, without job control, waited for it forever.) Keys typed meanwhile that the command doesn't
# read are dropped when it ends (Mikael's choice), so that they don't change the text afterwards.
open(h + '/.bashrc', 'w').write('[[ $- != *i* ]] && return\nsleep 1\n')
e = Ed(['--no-restore', 'sub/a.txt'], cwd=r, cols=120, rows=16, env={'SHELL': bash, 'HOME': h})
e.send('f10'); e.type('run echo start; echo after'); e.send('enter'); e.pump(0.3); e.send('\x1a'); e.type('typed')
e.wait_status('Exit status'); print('run, Ctrl+Z while .bashrc runs:', message(), [e.line(i).rstrip() for i in range(1, 3)])
e.send('esc', alt('b')); e.type('a.txt'); e.send('enter')
first = open(r + '/sub/a.txt').read().split('\n')[0]  # as the tests above left it
print('  keys typed meanwhile dropped:', e.line(1).rstrip() == first and not e.status().startswith(' Only one window'))
e.send(alt('x')); e.wait_exit()

# Error messages stand out on the status line: white on red, in every theme and both color depths (mono: bold, reverse video).
for theme in ('brief', 'dark', 'light', 'mono'):
    for colors in ('16', '256'):
        e = Ed(['--colors', colors, '--theme', theme, '--no-restore'], cwd=d, cols=60, rows=8)
        e.send(alt('g')); e.type('abc'); e.send('enter')
        error, field = e.screen.buffer[7][1], e.screen.buffer[7][58]
        style = ('bold' if error.bold else '') + (' reverse' if error.reverse else '')
        print('error color', theme, colors + ':', error.fg, error.bg, style, '| status line:', field.fg, field.bg); e.close()

# Commands no other test runs: Alt+Minus shows the previous buffer (round to the last); Alt+V the version, the same as --version
# gives; F9, Alt+F10 and Alt+P, which Blite doesn't have (no macro language, compiling or printing), say so; Alt+1 to Alt+9 and
# Alt+0 drop bookmarks 1 to 10, which Alt+J goes to; F10 exit leaves as Alt+X does, asking first about a modified buffer.
import subprocess
for n in range(1, 4):
    open(d + '/p%d.txt' % n, 'w').write(''.join('p%d line %d\n' % (n, i) for i in range(1, 21)))
e = Ed(['--no-backups', '--no-restore', 'p1.txt', 'p2.txt', 'p3.txt'], cwd=d, cols=80, rows=24)
def shown(): return re.search(r'p\d\.txt', e.line(0)).group(0)
e.send(alt('-')); first = shown(); e.send(alt('-')); print('Alt+Minus:', first, shown())
version = subprocess.run([os.environ.get('BL_BIN', 'blite'), '--version'], capture_output=True, text=True).stdout.split('\n')[0]
e.send(alt('v')); print('Alt+V gives --version\'s first line:', version in e.status(), version.startswith('Blite '))
for key in ('f9', '\x1b[21;3~', alt('p')):
    e.send(key); print('not in Blite:', re.sub(r'\s{3,}.*$', '', e.status().strip()))
for digit in '4567890':
    e.send(alt('g')); e.type('%d\r' % (int(digit) + 10 if digit != '0' else 20)); e.send(alt(digit))
for number in range(4, 11):
    e.send('cpgup', alt('j')); e.type('%d\r' % number)
    print('bookmark %d:' % number, e.line(e.cursor()[0]).strip())
e.send('f10'); e.type('exit\r'); print('F10 exit, nothing modified:', e.wait_exit())
assert open(d + '/p2.txt').read().count('\n') == 20
e = Ed(['--no-backups', '--no-restore', 'p1.txt'], cwd=d, cols=80, rows=24)
e.type('x'); e.send('f10'); e.type('exit\r'); print('F10 exit, p1.txt modified:', e.status().strip()[:50])
e.type('n'); print('answered n, stays:', not e.wait_exit(0.5))
e.send('f10'); e.type('exit\r'); e.type('y'); print('answered y, leaves without saving:', e.wait_exit(), open(d + '/p1.txt').readline().strip())

# --check-syntax finds a pattern that can't be used, here in a syntax folder of its own, and then exits with 1.
os.makedirs(d + '/syntax', exist_ok=True)
open(d + '/syntax/broken.nanorc', 'w').write('syntax "broken" "\\.broken$"\ncolor red "(unclosed"\ncolor green "fine"\n')
checked = subprocess.run([os.environ.get('BL_BIN', 'blite'), '--check-syntax', '--syntax-folder', d + '/syntax'],
                         capture_output=True, text=True)
print('--check-syntax:', [line.replace(d, 'D') for line in checked.stdout.splitlines() if 'cannot use' in line],
      checked.stdout.strip().endswith(', 1 unusable'), 'exit', checked.returncode)

# F10 del deletes a file and says so; a name that doesn't exist, or whose folder doesn't, gets an error naming it (it said "File
# deleted." before); a folder and a file the user may not delete get the system's reason. `~` is the home folder, here a test one.
os.makedirs(d + '/del/locked'); os.makedirs(d + '/del/folder')
for name in 'gone.txt', 'home.txt', 'locked/kept.txt': open(d + '/del/' + name, 'w').write('x\n')
os.chmod(d + '/del/locked', 0o555)
e = Ed(['--no-backups', '--no-restore'], cwd=d + '/del', env={'HOME': d + '/del'})
for name in 'gone.txt', 'nope.txt', 'no/such/dir/x.txt', 'folder', 'locked/kept.txt', '~/home.txt', '~/nope.txt':
    e.send('f10'); e.type('del ' + name); e.send('enter')
    print('del %s:' % name, repr(e.status().split('   ')[0].strip()))
e.close(); os.chmod(d + '/del/locked', 0o755)
print('left:', sorted(os.listdir(d + '/del')), os.listdir(d + '/del/locked'))

# Wrong answers get a message that says what is known or allowed: F10 theme, syntax, colors and ruler with values Blite doesn't
# know, the old block_search, an unknown command; Alt+W of a column block; Alt+R of the buffer's own file, a file or folder that
# doesn't exist, a folder, and a file that can't be read.
os.makedirs(d + '/wrong'); w = d + '/wrong'
open(w + '/a.txt', 'w').write('one\ntwo\n'); open(w + '/locked.txt', 'w').write('secret\n'); os.chmod(w + '/locked.txt', 0)
e = Ed(['--no-restore', '--no-backups', 'a.txt'], cwd=w)
def said(): return e.status().split('   ')[0].strip()
for command in ['theme nosuch', 'syntax nosuch', 'colors 17', 'colors abc', 'ruler abc', 'ruler -5', 'ruler 99999999999', 'ruler 0',
                'block_search', 'block_search on', 'nosuchcommand']:
    e.send('f10'); e.type(command); e.send('enter'); print('wrong answer, %s: %r' % (command, said())); e.send('esc')
e.send(alt('c'), 'down', 'right', alt('w')); print('wrong answer, Alt+W of a column block:', repr(said())); e.send('esc', 'esc')
for name in 'a.txt', 'missing.txt', 'no/dir/x.txt', '.', 'locked.txt':
    e.send(alt('r')); e.type(name); e.send('enter'); print('wrong answer, Alt+R %s: %r' % (name, said())); e.send('esc')
print('  the text:', [e.line(i) for i in (1, 2, 3)], '| modified:', '*' in e.line(0)); e.close()
os.chmod(w + '/locked.txt', 0o644)
