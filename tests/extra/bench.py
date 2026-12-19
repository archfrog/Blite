import os, sys, time, re, pty, pyte, fcntl, termios, struct
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from harness import *
def mem(pid):
    s=open(f'/proc/{pid}/status').read()
    return int(re.search(r'VmHWM:\s+(\d+)',s).group(1))
def spawn(binary, args):
    e=Ed.__new__(Ed); e.cols,e.rows=100,30; e.screen=pyte.Screen(100,30); e.stream=pyte.ByteStream(e.screen)
    t=time.time(); pid,fd=pty.fork()
    if pid==0:
        os.execvpe(binary,['bl']+args,dict(os.environ,TERM='xterm-256color'))
    e.pid,e.fd=pid,fd
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH',30,100,0,0))
    return e,t
def wait_for(e, pred, t0, limit=120):
    while time.time()-t0<limit:
        e.pump(0.005)
        if pred(): return time.time()-t0
    return float('nan')
binary=sys.argv[1]
HARNESS=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'harness.py')
BIG='/tmp/blite-bench-big.cs'
if not os.path.exists(BIG):
    with open(BIG,'w') as f:
        for i in range(200000):
            f.write('    public static int Method%d(int value) { return value * %d; } // comment %d\n' % (i, i, i))
best=9
for i in range(5):
    e,t=spawn(binary,['--no-restore',HARNESS])
    best=min(best,wait_for(e, lambda: 'import' in e.text(), t)); m=mem(e.pid); e.close()
print('  small file: on screen in %.0f ms, peak memory %.1f MB' % (best*1000, m/1024))
e,t=spawn(binary,['--no-restore',BIG])
d=wait_for(e, lambda: 'Method1(' in e.text(), t); print('  18 MB / 200,000 lines: on screen in %.2f s' % d)
t=time.time(); e.send('\x1b[6;5~', wait=0)
print('  Ctrl+PgDn to end: %.2f s' % wait_for(e, lambda: 'Method199999' in e.text(), t))
e.send('\x1b[5;5~', wait=0.5); e.send(alt('s'), wait=0.3); e.type('Method199998\\(', wait=0.2)
t=time.time(); e.send('\r', wait=0)
print('  search to line 199,999: %.2f s' % wait_for(e, lambda: e.cursor()[0]>0 and 'Line: 199999' in e.status(), t))
print('  peak memory: %d MB' % (mem(e.pid)//1024))
e.close()
