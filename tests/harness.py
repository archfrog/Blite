import os, pty, re, shutil, sys, time, select, struct, fcntl, termios, signal
import pyte

# Files that Blite and the suites make get the permissions expected/ holds, whatever the user's own umask is (some distributions
# give ordinary users 002). t_safe_save sets another one where it tests that Blite follows it.
os.umask(0o022)

# Where everything a run writes goes: a folder of its own that run_suites.sh makes with mktemp (/tmp/blite-XXXXXX) and removes
# when all is well, or /tmp/blite-ad-hoc for a suite run alone. Both are as long as each other, and what a suite prints shows
# /tmp/blite-XXXXXX for either, so that the output is the same every time, also where a path is on the screen.
TEST_ROOT = os.environ.get('BL_TESTS') or '/tmp/blite-ad-hoc'
SUITE = os.path.splitext(os.path.basename(sys.argv[0] or 'adhoc'))[0] or 'adhoc'
os.makedirs(TEST_ROOT, exist_ok=True)
# The empty folder in place of the user's own configuration (XDG_CONFIG_HOME).
NO_CONFIG = os.path.join(TEST_ROOT, 'no-config')

def suite_folder(name=None):
    """The path of a folder for this suite in the run's folder, named after the suite unless `name` is given; whatever an
    earlier run left there is removed. The caller makes the folder (os.makedirs), as it may want folders inside it."""
    path = os.path.join(TEST_ROOT, name or SUITE)
    shutil.rmtree(path, ignore_errors=True)
    return path

class _SteadyPaths:
    """Writes what a suite prints with /tmp/blite-XXXXXX for the run's folder, also where a screen shows only its start."""
    def __init__(self, stream): self.stream = stream
    def write(self, text):
        steady = re.sub(r'/tmp/blite-[A-Za-z0-9-]{1,6}', lambda m: '/tmp/blite-' + 'X' * (len(m.group(0)) - 11), text)
        return self.stream.write(steady)
    def __getattr__(self, name): return getattr(self.stream, name)
sys.stdout = _SteadyPaths(sys.stdout)

K = {
    'up': '\x1b[A', 'down': '\x1b[B', 'right': '\x1b[C', 'left': '\x1b[D',
    'home': '\x1b[H', 'end': '\x1b[F', 'pgup': '\x1b[5~', 'pgdn': '\x1b[6~',
    'ins': '\x1b[2~', 'del': '\x1b[3~', 'enter': '\r', 'tab': '\t', 'stab': '\x1b[Z',
    'bksp': '\x7f', 'esc': '\x1b',
    'f1': '\x1bOP', 'f2': '\x1bOQ', 'f3': '\x1bOR', 'f4': '\x1bOS',
    'f5': '\x1b[15~', 'f6': '\x1b[17~', 'f7': '\x1b[18~', 'f8': '\x1b[19~', 'f9': '\x1b[20~', 'f10': '\x1b[21~',
    'sf5': '\x1b[15;2~', 'sf6': '\x1b[17;2~', 'af5': '\x1b[15;3~', 'af6': '\x1b[17;3~',
    'cf5': '\x1b[15;5~', 'cf6': '\x1b[17;5~', 'af2': '\x1b[1;3Q', 'sf7': '\x1b[18;2~',
    'kp+': '\x1bOk', 'kp-': '\x1bOm', 'kp*': '\x1bOj',
    'cleft': '\x1b[1;5D', 'cright': '\x1b[1;5C', 'chome': '\x1b[1;5H', 'cend': '\x1b[1;5F',
    'cpgup': '\x1b[5;5~', 'cpgdn': '\x1b[6;5~', 'center': '\x1b[27;5;13~',
    'sup': '\x1b[1;2A', 'sdown': '\x1b[1;2B', 'sleft': '\x1b[1;2D', 'sright': '\x1b[1;2C',
    'cbksp': '\x08', 'abksp': '\x1b\x7f', 'cminus': '\x1f',
}

# The suite's own state folder (recovery files), emptied when the suite starts: a Blite whose terminal a test closes without
# stopping it first gets SIGHUP and leaves recovery files, which a later run would otherwise be asked about.
STATE_FOLDER = os.path.join(TEST_ROOT, 'state', SUITE)
shutil.rmtree(STATE_FOLDER, ignore_errors=True)

def alt(c): return '\x1b' + c
def ctrl(c): return chr(ord(c.lower()) - 96)
def without_version(text):
    """The text with Blite's version (the start message, "Blite 2.3.0.") as "Blite VERSION.", so that a release changes no output."""
    return re.sub(r'Blite \d+\.\d+\.\d+\.', 'Blite VERSION.', text)

class Ed:
    def __init__(self, args, cols=100, rows=30, cwd=None, env=None, options='--no-borders'):
        """Starts Blite. `options` go first in BLITE_FLAGS: without borders, the text is at the screen's left edge."""
        self.cols, self.rows = cols, rows
        self.screen = pyte.Screen(cols, rows)
        # pyte reads the Linux console's cursor sequences (\e[?113;0;112c) as a device query and fails on three numbers; it
        # would answer nobody anyway.
        self.screen.report_device_attributes = lambda *args, **kwargs: None
        self.stream = pyte.ByteStream(self.screen)
        pid, fd = pty.fork()
        if pid == 0:
            if cwd: os.chdir(cwd)
            # Not the user's own configuration: no global blite.cfg or syntax files, no BLITE_FLAGS (a test can set them).
            e = dict(os.environ, TERM='xterm-256color', XDG_CONFIG_HOME=NO_CONFIG, BLITE_FLAGS='')
            # Nor the user's recovery files: each suite has a state folder of its own, as the suites run at the same time.
            e['XDG_STATE_HOME'] = STATE_FOLDER
            # Nor the user's clipboard: without these two, Blite doesn't run wl-copy or xclip (t_clipboard has stand-ins for them).
            for name in ('WAYLAND_DISPLAY', 'DISPLAY'): e.pop(name, None)
            # The same wait after a lone Esc everywhere (ESC_DELAY): Blite waits longer over SSH, or as BLITE_ESCDELAY says, and
            # the tests would then read the screen before Esc had done anything.
            for name in ('SSH_CONNECTION', 'SSH_TTY', 'BLITE_ESCDELAY'): e.pop(name, None)
            # Nor the user's shell: F10 run and Alt+Z start $SHELL, which reads ~/.bashrc and the like. Without it, F10 run uses
            # /bin/sh -c, which reads nothing of the user's (ENV and BASH_ENV are gone too); a test that needs one sets SHELL.
            for name in ('SHELL', 'ENV', 'BASH_ENV'): e.pop(name, None)
            if env: e.update(env)
            e['BLITE_FLAGS'] = (options + ' ' + e['BLITE_FLAGS']).strip()
            os.execvpe(os.environ.get('BL_BIN','blite'), ['bl'] + args, e)
        self.pid, self.fd = pid, fd
        self.ended = False
        self.output = b''
        fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', rows, cols, 0, 0))
        os.kill(pid, signal.SIGWINCH)
        self.wait_first_screen()

    def wait_first_screen(self, t=10):
        """Waits until Blite has drawn its first screen, however slow the machine is; returns at once if Blite has ended."""
        end = time.time() + t
        while not self.status() and not self.ended:
            assert time.time() < end, 'Blite has not drawn its screen after %d seconds' % t
            self.pump(0.05)
            if self.status():
                self.settle(0.4, quiet_now=True)  # the rest of the first screen, and the redraw for the size

    def pump(self, t=0.15):
        end = time.time() + t
        while True:
            r, _, _ = select.select([self.fd], [], [], max(0, end - time.time()))
            if not r:
                if time.time() >= end: break
                continue
            try:
                data = os.read(self.fd, 65536)
            except OSError:
                data = b''
            if not data:
                self.ended = True
                break
            self.output += data # everything Blite wrote, for what pyte doesn't keep (the cursor's shape)
            self.stream.feed(data)

    # How long Blite's output must have been quiet before a key counts as handled. Blite draws all of a key's changes at once,
    # so this only has to cover the gaps between its writes (also enough for a sanitizer build; BL_QUIET=0.1 for a very slow
    # machine).
    QUIET = float(os.environ.get('BL_QUIET', '0.03'))
    # How long to wait for a key's first output, as not every key gives any. A machine where Blite needs longer than that needs a
    # larger BL_WAIT, or the next key or check comes too early.
    WAIT = float(os.environ.get('BL_WAIT', '0.12'))
    # How long Blite waits after a lone Esc before taking it for the Esc key, not the start of a longer key's sequence
    # (choose_escape_timeout in escape_sequence_parser.c, outside SSH and without BLITE_ESCDELAY, which Ed removes): Esc can't
    # draw anything sooner, so send() waits that much longer after it.
    ESC_DELAY = 0.06

    def settle(self, t, quiet_now=False):
        """
        Reads Blite's output until it has been quiet for QUIET seconds after something came (or, with quiet_now, from now on), or
        for t seconds at most.
        """
        end = time.time() + t
        quiet_from = time.time() if quiet_now else None  # when the last output came
        while not self.ended:
            now = time.time()
            limit = end if quiet_from is None else min(end, quiet_from + self.QUIET)
            if now >= limit: break
            r, _, _ = select.select([self.fd], [], [], limit - now)
            if not r: continue
            try:
                data = os.read(self.fd, 65536)
            except OSError:
                data = b''
            if not data:
                self.ended = True
                break
            self.output += data
            self.stream.feed(data)
            quiet_from = time.time()

    def send(self, *keys, wait=WAIT):
        """Sends keys one at a time, each when Blite has drawn what the one before did (or after `wait` seconds of nothing)."""
        for k in keys:
            s = K.get(k, k)
            os.write(self.fd, s.encode())
            self.settle(wait + (self.ESC_DELAY if s == '\x1b' else 0))

    def type(self, text, wait=WAIT):
        os.write(self.fd, text.encode())
        self.settle(wait)

    def text(self):
        return '\n'.join(l.rstrip() for l in self.screen.display)

    def line(self, n): return self.screen.display[n].rstrip()
    def status(self): return self.screen.display[-1].rstrip()
    def cursor(self): return (self.screen.cursor.y, self.screen.cursor.x)
    def cursor_shape(self):
        """The last cursor shape Blite asked for: xterm's DECSCUSR number, or the Linux console's \\e[?...c parameters."""
        import re as _re
        shapes = _re.findall(rb'\x1b\[(\d+) q|\x1b\[\?([\d;]+)c', self.output)
        return (shapes[-1][0] or shapes[-1][1]).decode() if shapes else None

    def show(self, title=''):
        print('-----', title, 'cursor', self.cursor())
        print(self.text())

    def resize(self, cols, rows):
        self.cols, self.rows = cols, rows
        self.screen.resize(rows, cols)
        fcntl.ioctl(self.fd, termios.TIOCSWINSZ, struct.pack('HHHH', rows, cols, 0, 0))
        os.kill(self.pid, signal.SIGWINCH)
        self.settle(0.3)

    def close(self):
        """Ends Blite: SIGUSR1 first, so that a build with AddressSanitizer reports its memory leaks before it exits (any other
        build ends at once, as SIGUSR1 does by default); SIGKILL if it hasn't ended within 3 seconds, as it may be busy."""
        try:
            os.kill(self.pid, signal.SIGUSR1)
            end = time.time() + 3
            while time.time() < end:
                if os.waitpid(self.pid, os.WNOHANG)[0]:
                    return
                self.pump(0.05)
            os.kill(self.pid, signal.SIGKILL)
            os.waitpid(self.pid, 0)
        except Exception:
            pass

    def wait_written(self, t=5):
        """
        Waits for Alt+W's answer: "Write successful.", or "... not written." for a buffer that hasn't changed, which Alt+W doesn't
        write (as BRIEF); for tests that check what keys did to the file, which may be nothing.
        """
        self.wait_screen(lambda e: 'Write successful' in e.status() or 'not written' in e.status(), "Alt+W's answer", t)

    def wait_status(self, text, t=5):
        """Waits until the status line shows `text`, however slow the machine is; fails after t seconds."""
        end = time.time() + t
        while text not in self.status():
            assert time.time() < end, 'no %r on the status line: %r' % (text, self.status())
            self.pump(0.05)

    def wait_screen(self, condition, what, t=5):
        """Waits until condition(self) holds for the screen, such as a popup having closed after a key, however slow the
        machine is; fails after t seconds, saying `what` was awaited."""
        end = time.time() + t
        while not condition(self):
            assert time.time() < end, 'waited %d seconds for %s' % (t, what)
            self.pump(0.05)

    def wait_exit(self, t=2):
        end = time.time() + t
        while time.time() < end:
            self.pump(0.1)
            p, st = os.waitpid(self.pid, os.WNOHANG)
            if p: return True
        return False

VGA = {'black':(0,0,0),'red':(170,0,0),'green':(0,170,0),'brown':(170,85,0),'blue':(0,0,170),
       'magenta':(170,0,170),'cyan':(0,170,170),'white':(170,170,170),'default':(170,170,170)}
VGAB = {'black':(85,85,85),'red':(255,85,85),'green':(85,255,85),'brown':(255,255,85),'blue':(85,85,255),
        'magenta':(255,85,255),'cyan':(85,255,255),'white':(255,255,255),'default':(255,255,255)}

def color(name, bold, default):
    import re as _re
    if _re.fullmatch(r'[0-9a-fA-F]{6}', name or ''):
        return tuple(int(name[i:i+2],16) for i in (0,2,4))
    if name.startswith('bright'):
        n = name[6:]
        return VGAB.get(n, VGAB.get('brown') if n=='yellow' else default)
    if name == 'default':
        return VGAB['white'] if bold and default != (0,0,0) else default
    if name not in VGA: return default
    return (VGAB if bold else VGA)[name]

def screenshot(ed, path):
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf', 15)
    cw, ch = 9, 18
    img = Image.new('RGB', (ed.cols*cw, ed.rows*ch), (0,0,0))
    d = ImageDraw.Draw(img)
    for y in range(ed.rows):
        row = ed.screen.buffer[y]
        for x in range(ed.cols):
            c = row[x]
            fg = color(c.fg, c.bold, (170,170,170))
            bg = color(c.bg, False, (0,0,0))
            if c.reverse: fg, bg = bg, fg
            d.rectangle([x*cw, y*ch, x*cw+cw-1, y*ch+ch-1], fill=bg)
            if c.data.strip():
                d.text((x*cw, y*ch), c.data, font=font, fill=fg)
    cy, cx = ed.screen.cursor.y, ed.screen.cursor.x
    d.rectangle([cx*cw, cy*ch+ch-5, cx*cw+cw-1, cy*ch+ch-1], fill=(255,255,255))
    img.save(path)
