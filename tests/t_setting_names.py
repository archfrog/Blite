from harness import *
import os, re, shutil

d = '/tmp/t_setting_names'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
cfg = d + '/.blite.cfg'
def start(args, cols=100):
    global e
    e = Ed(args, cwd=d, cols=cols, rows=10)
# Blite 2.0's names with "-" still work, also mixed with the new ones (the last one counts), and on/off mean yes/no; a wrong name is reported as it is written.
for text in ('tab-width = 3\nuse-tabs = no', 'tab_width = 3\nuse_tabs = off', 'tab-width = 5\ntab_width = 3\nuse_tabs = yes\nuse-tabs = no', 'tab_width = 5\ntab-width = 3\nuse-tabs = on\nuse_tabs = off'):
    open(cfg, 'w').write('[settings]\n' + text + '\n'); start(['--no-restore', 'a.txt']); assert 'New file' in e.status() and '.blite.cfg' not in e.status(), e.status()
    e.send('tab'); e.type('x'); assert e.status().rstrip().endswith('Char: 5') and e.line(1) == '   x', (text, e.status()); e.close()
open(cfg, 'w').write('[settings]\nhighlight_line = on\nshow-tab = on\nbackups = maybe\n'); start(['--no-restore', 'a.txt'], cols=250)
print(re.sub(r'\s{3,}UTF-8.*$', '', e.status().strip()).replace(d, 'D')); assert e.screen.buffer[1][0].bg != e.screen.buffer[2][0].bg; e.close(); os.remove(cfg)
print('ok setting names')
