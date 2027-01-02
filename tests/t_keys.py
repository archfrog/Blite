"""Key decoding: the escape sequences, control characters and UTF-8 that terminals send, beyond the ones the other suites use.

Each key is checked by what it does: where the cursor goes, the prompt it opens, the text it types, or, for a key without a
command, the name that the help's "Key-specific help" gives it ("The help doesn't describe F11."), which shows the key and its
modifiers as Blite decoded them.
"""
import os, re, time
from harness import Ed, alt, suite_folder

d = suite_folder(); os.makedirs(d)
lines_file = d + '/lines.txt'
open(lines_file, 'w').write(''.join('line %02d of the file\n' % n for n in range(1, 41)))

def position(e):
    found = re.search(r'Line: (\d+)\s+Char: (\d+)', e.status())
    return (int(found.group(1)), int(found.group(2))) if found else e.status().strip()

def raw(e, data, wait=0.3):
    """Sends bytes as they are (not as UTF-8), then waits until Blite has drawn what they did."""
    os.write(e.fd, data); e.settle(wait)

# Movement keys, each from line 10, character 5, of a 40-line file in a window of 28 text rows.
e = Ed(['--no-restore', lines_file], cols=100, rows=30)
def moved(sequence):
    e.send('cpgup', alt('g')); e.type('10\r'); e.send('right', 'right', 'right', 'right')
    assert position(e) == (10, 5), position(e)
    e.send(sequence)
    assert '*' not in e.screen.display[0], 'the key changed the text: %r' % e.line(e.screen.cursor.y)
    return position(e)
for name, sequence in [
        ('SS3 Up (cursor keys in application mode)', '\x1bOA'), ('SS3 Down', '\x1bOB'), ('SS3 Right', '\x1bOC'),
        ('SS3 Left', '\x1bOD'), ('SS3 Home', '\x1bOH'), ('SS3 End', '\x1bOF'),
        ('SS3 Ctrl+PgDn as ESC O 5 ~ is not a key: nothing', '\x1bO5~'),
        ('Home as CSI 1 ~ (the Linux console, tmux, screen)', '\x1b[1~'), ('End as CSI 4 ~', '\x1b[4~'),
        ('Home as CSI 7 ~ (rxvt)', '\x1b[7~'), ('End as CSI 8 ~ (rxvt)', '\x1b[8~'),
        ('Ctrl+PgUp as CSI 5 ^ (rxvt)', '\x1b[5^'), ('Ctrl+PgDn as CSI 6 ^ (rxvt)', '\x1b[6^'),
        ('Shift+End as CSI 8 $ (rxvt): right side of the window', '\x1b[8$'),
        ('Ctrl+End as SS3 with a modifier, ESC O 5 F: end of the window', '\x1bO5F'),
        ('Ctrl+End as ESC O 1 ; 5 F', '\x1bO1;5F'),
        ('kitty keypad Left', '\x1b[57417u'), ('kitty keypad Right', '\x1b[57418u'),
        ('kitty keypad PgUp', '\x1b[57421u'), ('kitty keypad PgDn', '\x1b[57422u'), ('kitty keypad End', '\x1b[57424u'),
        ('kitty keypad Home with Ctrl: top of the window', '\x1b[57423;5u'), ('kitty keypad 5 (Begin): nothing', '\x1b[57427u'),
        ('Esc alone, then [A late (its tail delayed): Up', None), ('Esc alone, then OB late: Down', None)]:
    if sequence is None:
        e.send('cpgup', alt('g')); e.type('10\r'); e.send('right', 'right', 'right', 'right')
        tail = '[A' if '[A' in name else 'OB'
        os.write(e.fd, b'\x1b'); time.sleep(0.3); e.type(tail)
        assert '*' not in e.screen.display[0], 'the tail was typed: %r' % e.line(e.screen.cursor.y)
        print('move:', name, '->', position(e))
    else:
        print('move:', name, '->', moved(sequence))
e.close()

# Keys that type or change text, each in a new empty buffer.
def typed(keys, raw_bytes=None):
    e = Ed(['--no-restore'], cols=100, rows=12)
    e.type('ab'); e.send('left')
    if raw_bytes is not None:
        raw(e, raw_bytes)
    else:
        for k in keys:
            if k == 'pause':
                time.sleep(0.4); e.settle(0.2)  # past the 150 ms that Blite waits for the rest of a sequence
            else:
                e.send(k)
    shown = [e.line(n) for n in range(1, 5)]
    while shown and shown[-1] == '':
        shown.pop()
    result = (shown, position(e), e.status().strip()[:50] if 'Line:' not in e.status() else '')
    e.close()
    return result
for name, keys, raw_bytes in [
        ('SS3 keypad digits 0-9 (keypad application mode)', ['\x1bO' + c for c in 'pqrstuvwxy'], None),
        ('SS3 keypad / . , = (o n l X)', ['\x1bOo', '\x1bOn', '\x1bOl', '\x1bOX'], None),
        ('SS3 keypad Enter (ESC O M) splits the line', ['\x1bOM'], None),
        ('kitty keypad = and separator', ['\x1b[57415u', '\x1b[57416u'], None),
        ('kitty keypad Del', ['\x1b[57426u'], None),
        ('kitty Shift+A (CSI 65 ; 2 u)', ['\x1b[65;2u'], None),
        ('Ctrl+J (LF) is Ctrl+Enter: opens a line', ['\n'], None),
        ('Ctrl+Enter, xterm modifyOtherKeys (CSI 27 ; 5 ; 13 ~)', ['\x1b[27;5;13~'], None),
        ('Shift+Enter, modifyOtherKeys', ['\x1b[27;2;13~'], None),
        ('Alt+D, modifyOtherKeys (CSI 27 ; 3 ; 100 ~): deletes the line', ['\x1b[27;3;100~'], None),
        ('a 4-byte UTF-8 character (an emoji) and a musical sign', ['\U0001F600', '\U0001D11E'], None),
        ('Shift+Del as CSI 3 $ (rxvt) cuts; Shift+Ins as CSI 2 $ pastes, twice', [alt('l'), '\x1b[3$', '\x1b[2$', '\x1b[2$'], None),
        ('a byte that is not UTF-8 (0xFF) is Latin-1', None, b'\xff'),
        ('a UTF-8 character cut short (E2 82, then nothing): its first byte as Latin-1', None, b'\xe2\x82'),
        ('Esc alone, then [x late: not a key, typed', ['\x1b', 'pause', '[x'], None),
        ('Esc alone, then Oz late: not a key, typed', ['\x1b', 'pause', 'Oz'], None),
        # Only the very next byte can be a late tail: after another key, "OQ" and "[A" are text (not F2 and Up).
        ('Esc alone, then x, OQ and [A: typed', ['\x1b', 'pause', 'xOQ[Ay'], None),
        ('a CSI sequence cut short (ESC [ 1 2, then nothing): Alt+[ and the 12 typed', ['\x1b[12', 'pause'], None),
        ('a bracketed paste with CR LF and a lone CR', ['\x1b[200~one\r\ntwo\rthree\x1b[201~'], None),
        ('a bracketed paste that is not UTF-8 is Latin-1', None, b'\x1b[200~caf\xe9\x1b[201~')]:
    print('text:', name, '->', typed(keys, raw_bytes))

# A lone ESC O, when nothing follows, is Alt+O: its prompt opens.
e = Ed(['--no-restore'], cols=100, rows=12)
os.write(e.fd, b'\x1bO'); time.sleep(0.4); e.settle(0.2)
print('ESC O alone (Alt+O) ->', e.status().strip()[:40]); e.send('esc'); e.close()

# The Linux console's F1-F5 (ESC [ [ A to E), by the prompts they open.
for letter, key in zip('ABCDE', ('F1', 'F2', 'F3', 'F4', 'F5')):
    e = Ed(['--no-restore', lines_file], cols=100, rows=30)
    e.send(key.lower()); expected = e.status().strip()[:45]; e.send('esc', 'esc')
    e.send('\x1b[[' + letter); got = e.status().strip()[:45]
    print('Linux console', key, '(ESC [ [ %s):' % letter, 'the same as', key + ':', got == expected, '|', got)
    e.close()

# Keys without a command, named by the key-specific help.
e = Ed(['--no-restore'], cols=100, rows=30)
e.send(alt('h'), 'down', 'down', '\r')
assert 'Press the key' in e.status(), e.status()
def help_name(sequence):
    """The key's name as the key-specific help gives it; "nothing" if Blite ignored it (the marker's name is still shown)."""
    e.send('\x1b[24;7~')  # the marker: Ctrl+Alt+F12, a key without a command that nothing here tests
    e.send(sequence)
    if sequence.endswith('\x1b'):
        e.pump(0.5)  # Esc Esc waits, as a lone Esc does, for a sequence that may follow (urxvt's Alt with a key)
    if e.status().strip().startswith("The help doesn't describe Ctrl+Alt+F12."):
        return 'nothing'
    found = re.search(r"doesn't describe (.*)\. Press another key", e.status())
    if found:
        return found.group(1)
    title = [l for l in e.screen.display if '╔' in l][-1].strip().strip('═╔╗ ')
    e.send('esc')  # a section was shown: back to the question
    return 'its section, ' + title
for name, sequence in [
        ('F11 (CSI 23 ~)', '\x1b[23~'), ('F12 (CSI 24 ~)', '\x1b[24~'), ('Shift+F12 (CSI 24 ; 2 ~)', '\x1b[24;2~'),
        ('Ctrl+Space (NUL)', '\x00'), ('Ctrl+\\ (1C)', '\x1c'), ('Ctrl+] (1D)', '\x1d'), ('Ctrl+^ (1E)', '\x1e'),
        ('Esc Esc', '\x1b\x1b'), ('Alt+Esc as CSI 27 ; 3 u (kitty)', '\x1b[27;3u'),
        # urxvt sends Alt with a function key, an arrow or PgUp as ESC and then the key's own sequence (ESC-FUNCTION-KEYS).
        ('Alt+F2 as ESC ESC [ 12 ~ (urxvt)', '\x1b\x1b[12~'), ('Alt+F2 as ESC ESC O Q', '\x1b\x1bOQ'),
        ('Alt+Up as ESC ESC [ A (urxvt)', '\x1b\x1b[A'), ('Alt+PgUp as ESC ESC [ 5 ~ (urxvt)', '\x1b\x1b[5~'),
        ('Ctrl+Alt+F1 as ESC ESC [ 11 ^ (urxvt)', '\x1b\x1b[11^'),
        ('Ctrl+F1 as CSI 11 ^ (rxvt)', '\x1b[11^'), ('Ctrl+Shift+PgUp as CSI 5 @ (rxvt)', '\x1b[5@'),
        ('Ctrl+F1 as SS3 ESC O 5 P', '\x1bO5P'), ('Ctrl+F1 as ESC O 1 ; 5 P', '\x1bO1;5P'),
        ('Alt+F1 as ESC O 1 ; 3 P', '\x1bO1;3P'), ('Shift+F3 as ESC O 2 R', '\x1bO2R'),
        ('Ctrl+Tab, modifyOtherKeys (CSI 27 ; 5 ; 9 ~)', '\x1b[27;5;9~'),
        ('Ctrl+Alt+Up (CSI 1 ; 7 A)', '\x1b[1;7A'), ('Meta+Up (CSI 1 ; 9 A) counts as Alt', '\x1b[1;9A')]:
    print('help names', name, '->', help_name(sequence))
e.close()

# rxvt's own keys (urxvt's manual, "Key Codes"): Shift+arrows are ESC [ a to d and Ctrl+arrows ESC O a to d, in every terminal (as
# nothing else sends them); ESC [ c with parameters is a reply, not a key. VT220's F13 to F20 (ESC [ 25 ~ to 34 ~) are the shifted
# function keys, counted by TERM: Shift+F3 to F10 in rxvt (whose Shift+F1 and F2 are F11 and F12), Shift+F1 to F8 on the Linux
# console, and F13 to F20, which Blite doesn't use, elsewhere. ^ adds Ctrl, as for the other keys.
e = Ed(['--no-restore', lines_file], cols=100, rows=30, options='--no-borders')
e.send('f3', 'down')  # a window below: Shift+Up and Shift+Down move between the two
row = e.cursor()[0]; e.send('\x1b[a'); up = e.cursor()[0]; e.send('\x1b[b')
print('rxvt Shift+Up, Shift+Down (ESC [ a, b): to the window above and back:', up < row, e.cursor()[0] == row)
e.send('\x1b[1;2c'); print('ESC [ 1 ; 2 c (a reply, not a key): nothing:', e.cursor()[0] == row, '*' not in e.screen.display[0])
e.close()
e = Ed(['--no-restore', lines_file], cols=100, rows=30)
e.send('f3', 'right')  # a window to the right: Shift+Left and Shift+Right
column = e.cursor()[1]; e.send('\x1b[d'); left = e.cursor()[1]; e.send('\x1b[c')
print('rxvt Shift+Left, Shift+Right (ESC [ d, c): to the window on the left and back:', left < column, e.cursor()[1] == column)
e.close()
e = Ed(['--no-restore', lines_file], cols=100, rows=30)
e.send('\x1bOc'); right = position(e); e.send('\x1bOc', '\x1bOd')
print('rxvt Ctrl+Right, Ctrl+Left (ESC O c, d): word by word:', right, position(e))
e.send(alt('h'), 'down', 'down', '\r')
print('rxvt Ctrl+Up, Ctrl+Down (ESC O a, b):', help_name('\x1bOa'), '/', help_name('\x1bOb'))
e.close()
for term in ('rxvt-unicode-256color', 'linux', 'xterm-256color'):
    e = Ed(['--no-restore'], cols=100, rows=30, env={'TERM': term})
    e.send(alt('h'), 'down', 'down', '\r')
    names = [help_name('\x1b[%d~' % n) for n in (23, 24, 25, 26, 28, 29, 31, 32, 33, 34)]
    print('TERM=%s, ESC [ 23 ~ to 34 ~:' % term, ' | '.join(names))
    print('TERM=%s, ESC [ 28 ^:' % term, help_name('\x1b[28^'))
    e.close()
for term, sequence in (('rxvt-unicode-256color', '\x1b[28~'), ('linux', '\x1b[31~'), ('xterm-256color', '\x1b[28~')):
    e = Ed(['--no-restore', lines_file], cols=100, rows=30, env={'TERM': term})
    e.send('f5'); e.type('of the\r'); first = position(e); e.send(sequence)
    print('TERM=%s, Shift+F5 as %r searches again:' % (term, sequence), first, '->', position(e))
    e.close()
# Alt+Q shows "Quote:" and puts the next key in as its character: Ctrl+letter, Ctrl+\ ] ^ - and Ctrl+Space as the control
# characters 0x01-0x1F and NUL, Tab, Enter (CR), Esc and Backspace as theirs, saved as they are. A key without a character runs
# its command (Down, Alt+U), and a paste is refused out loud.
def quoted(label, keys):
    open(d + '/q.txt', 'wb').write(b'ab\ncd\n')
    e = Ed(['--no-restore', '--no-backups', 'q.txt'], cwd=d); e.send('right', alt('q')); asked = e.status().split('   ')[0].strip()
    e.send(*keys); message = e.status().split('   ')[0].strip(); cursor = position(e)
    e.send(alt('w')); e.wait_written(); e.close()
    print('Alt+Q %s: %r -> %r, %s, %r' % (label, asked, message, cursor, open(d + '/q.txt', 'rb').read()))
for label, keys in [('Ctrl+A', ['\x01']), ('Ctrl+Z', ['\x1a']), ('Ctrl+\\', ['\x1c']), ('Ctrl+]', ['\x1d']), ('Ctrl+^', ['\x1e']),
                    ('Ctrl+-', ['\x1f']), ('Ctrl+Space', ['\x00']), ('Tab', ['tab']), ('Enter', ['enter']), ('Esc', ['esc']),
                    ('Backspace', ['bksp']), ('x', ['x']), ('Down', ['down']), ('Alt+U', [alt('u')]),
                    ('a paste', ['\x1b[200~pasted\x1b[201~'])]:
    quoted(label, keys)
print('done')
