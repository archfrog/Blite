"""Key decoding: the escape sequences, control characters and UTF-8 that terminals send, beyond the ones the other suites use.

Each key is checked by what it does: where the cursor goes, the prompt it opens, the text it types, or, for a key without a
command, the name that the help's "Key-specific help" gives it ("The help doesn't describe F11."), which shows the key and its
modifiers as Blite decoded them.
"""
import os, re, time
from harness import Ed, alt

d = '/tmp/blite-test-keys'; os.makedirs(d, exist_ok=True)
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
    e.send(sequence)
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
        ('Ctrl+F1 as CSI 11 ^ (rxvt)', '\x1b[11^'), ('Ctrl+Shift+PgUp as CSI 5 @ (rxvt)', '\x1b[5@'),
        ('Ctrl+F1 as SS3 ESC O 5 P', '\x1bO5P'), ('Ctrl+F1 as ESC O 1 ; 5 P', '\x1bO1;5P'),
        ('Alt+F1 as ESC O 1 ; 3 P', '\x1bO1;3P'), ('Shift+F3 as ESC O 2 R', '\x1bO2R'),
        ('Ctrl+Tab, modifyOtherKeys (CSI 27 ; 5 ; 9 ~)', '\x1b[27;5;9~'),
        ('Ctrl+Alt+Up (CSI 1 ; 7 A)', '\x1b[1;7A'), ('Meta+Up (CSI 1 ; 9 A) counts as Alt', '\x1b[1;9A')]:
    print('help names', name, '->', help_name(sequence))
e.close()
print('done')
