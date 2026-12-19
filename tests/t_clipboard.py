from harness import *
import base64, os, shutil, time

# The shared clipboard, with stand-ins for wl-copy, wl-paste and xclip that use a file: the real clipboard is never touched.
d='/tmp/t_clipboard'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d+'/bin'); os.makedirs(d+'/x11'); os.makedirs(d+'/broken')
CLIP = d + '/clipboard'; LOG = d + '/log'
def program(path, text): open(d+'/'+path, 'w').write('#!/bin/sh\n' + text); os.chmod(d+'/'+path, 0o755)
program('bin/wl-copy', 'echo "copy $*" >> %s; cat > %s; (sleep 3) &\n' % (LOG, CLIP)); program('bin/wl-paste', 'echo "paste $*" >> %s; cat %s\n' % (LOG, CLIP))
program('x11/xclip', 'echo "xclip $*" >> %s; case "$*" in *-o*) cat %s;; *) cat > %s;; esac\n' % (LOG, CLIP, CLIP))
program('broken/wl-copy', 'sleep 30\n'); program('broken/wl-paste', 'sleep 30\n')
def clip(data=None):
    if data is not None: open(CLIP, 'wb').write(data.encode() if isinstance(data, str) else data); return None
    return open(CLIP, 'rb').read().decode() if os.path.exists(CLIP) else None
def log(): text = open(LOG).read() if os.path.exists(LOG) else ''; open(LOG, 'w').close(); return text.split('\n')[:-1]
def start(text='one\ntwo\nthree\n', *args, tools='bin', desktop='WAYLAND_DISPLAY', cols=100):
    global e
    if os.path.exists(CLIP): os.remove(CLIP)
    log(); open(d+'/a.txt', 'w').write(text); env = {'PATH': d + '/' + tools + ':/usr/bin:/bin'}
    if desktop: env[desktop] = 'stand-in'
    e = Ed(['--no-restore', '--no-backups', 'a.txt'] + list(args), cwd=d, cols=cols, rows=14, env=env)
def look(): time.sleep(0.55)  # Blite looks at the clipboard at most every half second
def lines(count): return [e.line(i) for i in range(1, count + 1)]
WAIT = 0.4

# Every kind of block goes to the clipboard, and comes back as what it was.
start('abc\ndefg\nhi\n'); e.send('kp+', wait=WAIT); assert clip() == 'abc\n', clip(); print(log()); e.send('down', 'ins', wait=WAIT); assert lines(4) == ['abc', 'abc', 'defg', 'hi'], lines(4); e.close()
start('abc\ndefg\nhi\n'); e.send('right', alt('c'), 'right', 'down', 'kp+', wait=WAIT); assert clip() == 'bc\nef', clip(); look(); e.send(*['home'] * 3, 'ins', wait=WAIT); assert lines(2) == ['bcabc', 'efdefg'], lines(2); e.close()
start('abc\ndefg\nhi\n'); e.send('right', alt('a'), 'down', 'kp-', wait=WAIT); assert clip() == 'bc\nd' and lines(1) == ['aefg'], (clip(), lines(1)); look(); e.send('ins', wait=WAIT); assert lines(2) == ['abc', 'defg'], lines(2); e.close()
start('blåbær 中文 😀\n'); e.send('kp-', wait=WAIT); assert clip() == 'blåbær 中文 😀\n' and lines(1) == ['']; e.close()
# What another program copied later is pasted instead, at the cursor, in a buffer and at a prompt; also without anything copied in Blite.
start(); e.send('kp+', wait=WAIT); look(); clip('ny\r\nlinje æ'); e.send('right', 'ins', wait=WAIT); assert lines(2) == ['ony', 'linje æne'], lines(2); log()
e.send('ins', 'ins'); assert log() in ([], ['paste --no-newline --type text']), 'looks at most twice a second'; e.send('kp+', wait=WAIT); assert clip() == e.line(e.cursor()[0]) + '\n'; e.close()
start(); clip('from outside'); e.send('ins', wait=WAIT); assert lines(1) == ['from outsideone'], lines(1); e.close()
start(); clip('two\nlines'); e.send('f5'); e.send('ins', wait=WAIT); assert e.status().rstrip().endswith('two'), e.status(); e.send('esc'); e.close()
# Nothing there, an empty clipboard, or a clipboard that cannot be read as text.
start(); e.send('ins', wait=WAIT); print(e.status().split('   ')[0]); clip(''); look(); e.send('ins', wait=WAIT); assert 'Scrap is empty.' in e.status(); clip(b'bad \xff\n'); look(); e.send('ins', wait=WAIT); print(repr(e.line(1))); e.close()
# More than a pipe holds at once, both ways.
big = ''.join('line %d\n' % i for i in range(30000)); start(big); e.send(alt('l'), 'cpgdn', 'kp+', wait=1); assert clip() == big, len(clip())
clip(big * 2); look(); e.send('ins', wait=1); e.send('cpgdn'); e.wait_status('Line: 90'); e.close()
# xclip under X11; --no-clipboard and the setting.
start(tools='x11', desktop='DISPLAY'); e.send('kp+', wait=WAIT); assert clip() == 'one\n'; clip('x'); look(); e.send('ins', wait=WAIT); assert lines(1) == ['xone'], lines(1); print('\n'.join(log())); e.close()
for args, cfg in ((['--no-clipboard'], ''), ([], '[settings]\nclipboard = no\n')):
    open(d+'/.blite.cfg', 'w').write(cfg); start('one\ntwo\n', *args); clip('outside'); e.send('kp+', 'ins', wait=WAIT); assert lines(3) == ['one', 'one', 'two'] and clip() == 'outside' and log() == []; e.close()
os.remove(d+'/.blite.cfg')
# Programs that hang are stopped after a while, and the scrap still works; one that is missing is no problem.
start(tools='broken'); begun = time.time(); e.send('kp+', wait=0.1); e.wait_status('copied to scrap', 6); seconds = time.time() - begun; assert 1.5 < seconds < 5, seconds; look(); e.send('down', 'ins', wait=1.6); assert lines(2) == ['one', 'one'], lines(2); e.close()
# Without a desktop the terminal is asked; the text is the same, and nothing of it is seen on the screen.
class Raw(Ed):
    raw = b''
    def pump(self, t=0.15):
        feed = self.stream.feed
        def keep(data): self.raw += data; feed(data)
        self.stream.feed = keep; super().pump(t); self.stream.feed = feed
for text in 'a\n', 'ab\n', 'abc\n', 'blåbær 中文\n':
    open(d+'/a.txt', 'w').write(text); e = Raw(['--no-restore', 'a.txt'], cwd=d, cols=60, rows=8); before = lines(5); e.send('kp+', wait=WAIT)
    sent = e.raw.split(b'\x1b]52;c;')[1].split(b'\x1b\\')[0]; assert base64.b64decode(sent).decode() == text and lines(5) == before, (sent, lines(5)); e.send('ins'); assert e.line(1) == text[:-1]; e.close()
e = Raw(['--no-restore', 'a.txt'], cwd=d, cols=60, rows=8, env={'TERM': 'linux'}); e.send('kp+', wait=WAIT); assert b']52;' not in e.raw; e.close()
print('ok clipboard')
