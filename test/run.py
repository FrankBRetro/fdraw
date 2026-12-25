#!/usr/bin/env python3
"""Tests for FDraw.   run.py SPASM-FOLDER FDRAW.PRG [test names]
Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)

The program runs on the simulated Atari from the spasm project (tests/emu), driven by scripts: mouse, keys, and what has
to be on the screen. Its drive C: is a folder here. SHOTS=folder keeps the pictures that the scripts take."""
import glob, os, shutil, subprocess, sys, tempfile, unittest

SPASM, PRG = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NAME = os.path.basename(PRG)
WORK = tempfile.mkdtemp(prefix='gem')
EMU = os.path.join(WORK, 'emu68')


class App(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(dir=WORK)
        os.mkdir(os.path.join(self.d, 'CLIPBRD'))
        shutil.copy(PRG, os.path.join(self.d, NAME))

    def put(self, n, s):
        p = os.path.join(self.d, n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(s if isinstance(s, bytes) else s.replace('\n', '\r\n').encode('latin-1'))

    def get(self, n, how='latin-1'):
        with open(os.path.join(self.d, n), 'rb') as f:
            s = f.read()
        return s.decode(how).replace('\r\n', '\n') if how else s

    def there(self, n):
        return os.path.exists(os.path.join(self.d, n))

    def run_(self, script, *args, multi=True, limit=9000, **env):
        self.put('../s', script)
        e = dict(os.environ, EMU_LONG='1', **{k: str(v) for k, v in env.items()})
        if multi:
            e.update(EMU_MULTI='1', EMU_MINT='1')
        r = subprocess.run([EMU, '-max', str(limit), '-gem', '../s', NAME, *args], cwd=self.d, env=e, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        out = r.stdout.decode('latin-1')
        for p in glob.glob(os.path.join(self.d, '*.ppm')):
            if os.environ.get('SHOTS'):
                shutil.copy(p, os.path.join(os.environ['SHOTS'], self._testMethodName + '-' + os.path.basename(p)))
            os.remove(p)
        self.assertEqual(r.returncode, 0, out)
        self.assertNotIn('left open', out)
        return out

    MODES = {}, {'EMU_MONO': 1}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}


SAMPLE = '''FDRAW 1 2100 2970 50
B 0 300 200 800 500 1 6 0 5 0 0 12 0
T 0 360 310 0 0 1 -1 0 3 0 0 14 1 "FSheet"
R 0 1000 200 1500 500 4 5 0 10 0 0 12 0
T 0 1070 310 0 0 1 -1 0 3 0 0 14 0 "FDraw"
L 0 800 350 1000 350 2 -1 0 5 0 1 12 0
O 0 300 650 800 1000 1 2 4 3 0 0 12 0
P 0 0 0 0 0 12 3 0 3 0 0 12 0 4 1000 1000 1100 700 1300 650 1450 950
C 0 0 0 0 0 10 -1 0 10 0 1 12 0 4 350 1150 550 1050 750 1200 950 1100
L 0 300 1250 1500 1250 1 -1 0 3 2 3 12 0
'''
LEAVE = 'key ^Q\nclicktext Discard\n'


class Tests(App):
    def rexx(self, *pairs, **more):             # commands with their answers
        s = ''
        for p in pairs:
            c, want = p if isinstance(p, tuple) else (p, None)
            rc = 0
            if c[0] == '!':
                rc, c = 10, c[1:]
            s += 'rexx %d %s\n' % (rc, c) + ('result %s\n' % want if want is not None else '')
        return self.run_(more.get('before', '') + s + more.get('end', 'rexx 0 SAVE C:\\OUT.FDR\n' + LEAVE), *more.get('args', ()), EMU_REXX=1)

    def saved(self):
        return self.get('OUT.FDR').split('\n')[1:-1]

    def test_views(self):
        self.put('A.FDR', SAMPLE)
        for env in self.MODES:
            self.run_('expect A.FDR\nexpect FSheet\nshot a.ppm\nmenu View|Whole\nmenu View|Show the grid\nkey ^A\nshot b.ppm\nmenu View|Real\nmenu File|Paper\nexpect A4\nshot c.ppm\nkey Undo\nkey ^Q\n', 'A.FDR', **env)

    def test_low(self):                         # ST low: everything can be reached
        self.put('A.FDR', SAMPLE)
        self.run_('expect A.FDR\nexpect Tools\nclick 24 44\ndrag 180 60 230 100\nshot a.ppm\nmenu View|Whole\nmenu File|Paper\nexpect A4\nexpect Cancel\nshot b.ppm\nkey Undo\nmenu View|Theme\nexpect Colours\nkey Undo\nkey ^S\nkey ^Q\n', 'A.FDR', EMU_LOW=1)
        self.assertEqual(len(self.get('A.FDR').split('\n')), len(SAMPLE.split('\n')) + 1)

    def test_mouse(self):                       # the page begins at 145, 61 or so: only the sizes are looked at
        self.run_('expect Untitled\nclick 92 57\ndrag 200 100 306 206\nclick 24 57\nclick 250 150\nshot a.ppm\nkey ^S\nkey Esc\ntype M.FDR\nkey Return\nexpect M.FDR\nkey ^Q\n')
        k, g, x0, y0, x1, y1, *rest = self.get('M.FDR').split('\n')[1].split()
        self.assertEqual((k, int(x1) - int(x0), int(y1) - int(y0)), ('B', 300, 300))
        self.assertEqual([int(v) % 50 for v in (x0, y0, x1, y1)], [0] * 4)

    def test_things(self):
        self.rexx(('BOX 100 200 50 80', '1'), ('OVAL 0 0 10 10', '2'), ('LINE 5 5 100 200', '3'), ('POLYGON 0 0 100 0 100 100', '4'), ('TEXT 300 300 Hello "you"', '5'), '!BOX 1 2 3', '!POLYGON 1 2 3', '!TEXT 1 2', ('LIST', '4 POLYGON 0 0 100 100'))
        s = self.saved()
        self.assertTrue(s[0].startswith('B 0 50 80 100 200 1 -1 '))
        self.assertTrue(s[4].endswith('"Hello "you""'))
        self.put('B.FDR', self.get('OUT.FDR'))
        self.rexx(args=('B.FDR',), end='rexx 0 SAVE C:\\C.FDR\nrexx 0 QUIT\n')
        self.assertEqual(self.get('C.FDR'), self.get('B.FDR'))

    def test_moving(self):
        self.rexx('BOX 100 100 200 200', 'BOX 300 100 400 300', ('SELECT ALL', '2'), 'GROUP', ('SELECT 1', '2'), 'MOVE 10 -20', 'FIT 0 0 600 400', 'UNGROUP', ('SELECT 1', '1'), 'MOVE 5 5', 'UNDO', 'UNDO', 'REDO', '!SELECT 7', 'SELECT NONE', '!MOVE 1 1')
        self.assertEqual([l.split()[:6] for l in self.saved()], ['B 0 0 0 200 200'.split(), 'B 0 400 0 600 400'.split()])

    def test_arranging(self):
        self.rexx('BOX 0 0 100 100', 'BOX 300 50 400 90', 'SELECT ALL', 'ALIGN TOP', 'ALIGN RIGHT', 'SELECT 1', 'FRONT', 'TURN', 'LINE 0 0 100 20', 'TURN')
        self.assertEqual([l.split()[2:6] for l in self.saved()], ['300 0 400 40'.split(), '300 0 400 100'.split(), '60 -40 40 60'.split()])

    def test_looks(self):
        self.rexx('LOOK FILL 3', 'LOOK WIDTH 20', 'BOX 0 0 100 100', 'LOOK LINE -1', '!LOOK COLOUR 3', 'SELECT NONE', 'LOOK FILL 4', 'OVAL 0 0 50 50')
        self.assertEqual([l.split()[6:10] for l in self.saved()], ['-1 3 0 20'.split(), '-1 4 0 20'.split()])

    def test_gem_there_and_back(self):          # what FDraw writes as a metafile it reads again as nearly the same
        self.put('A.FDR', SAMPLE)
        self.rexx('EXPORT C:\\A.GEM', args=('A.FDR',), end='rexx 0 QUIT\n')
        g = self.get('A.GEM', None)
        self.assertEqual(g[:8], b'\xff\xff\0\x18\0\x65\0\x02')
        self.assertEqual(g[16:20], (2100 + 1).to_bytes(2, 'big') + (2970 + 1).to_bytes(2, 'big'))
        self.rexx(('DRAWING 0 0 C:\\A.GEM', None), 'EXPORT C:\\B.PDF')
        s = self.saved()
        near = lambda kind, *box: any(l.split()[0] in kind and all(abs(int(a) - b) < 8 for a, b in zip(l.split()[2:6], box)) for l in s)
        self.assertTrue(near('B', 300, 200, 800, 500))
        self.assertTrue(near('O', 300, 650, 800, 1000))
        self.assertTrue(near('L', 800, 350, 1000, 350))
        self.assertTrue(near('P', 1000, 650, 1450, 1000))
        t = [l for l in s if l.startswith('T')]
        self.assertEqual(len(t), 2)
        self.assertIn('"FSheet"', t[0])

    def test_pdf(self):
        self.put('A.FDR', SAMPLE)
        self.rexx('EXPORT C:\\A.PDF', '!EXPORT C:\\NO\\A.PDF', args=('A.FDR',), end='rexx 0 QUIT\n')
        p = self.get('A.PDF', None)
        self.assertTrue(p.startswith(b'%PDF-1.4') and p.endswith(b'%%EOF\n'))
        at = int(p.split(b'startxref\n')[1].split()[0])
        self.assertEqual(p[at:at + 4], b'xref')
        rows = p[at:].split(b'\n')
        for i in range(1, int(rows[1].split()[1])):
            o = int(rows[2 + i][:10])
            self.assertEqual(p[o:].split(b' ')[0], b'%d' % i)
        self.assertIn(b'/MediaBox [0 0 595 842]', p)
        if shutil.which('pdftotext'):
            self.assertIn('FSheet', subprocess.run(['pdftotext', os.path.join(self.d, 'A.PDF'), '-'], stdout=subprocess.PIPE).stdout.decode())

    def test_clipboard(self):
        self.put('A.FDR', SAMPLE)
        self.run_('expect A.FDR\nkey ^A\nkey ^C\nkey ^V\nkey ^Z\nkey ^Y\nkey ^S\nkey ^Q\n', 'A.FDR')
        self.assertEqual(len(self.get('A.FDR').split('\n')), 1 + 18 + 1)
        for n in 'SCRAP.FDR', 'SCRAP.GEM':
            self.assertTrue(self.there('CLIPBRD/' + n))
        os.remove(os.path.join(self.d, 'CLIPBRD/SCRAP.FDR'))
        self.run_('key ^V\nexpect FSheet\nshot a.ppm\n' + LEAVE)            # as from another program
        os.remove(os.path.join(self.d, 'CLIPBRD/SCRAP.GEM'))
        self.put('CLIPBRD/SCRAP.TXT', 'First line\nSecond line\n')
        self.run_('key ^V\nexpect First line\nexpect Second line\n' + LEAVE)

    def test_address(self):                     # from FContact, or what stands for it
        self.put('PEER.TXT', 'FIND ann\t0\t2 Ann Smith|5 Joanna Bell\nADDRESS 5\t0\tJoanna Bell|1 Low Road|Leith\n')
        out = self.run_('menu Edit|Address\ntype ann\nkey Return\nkey Down\nkey Return\nexpect Joanna Bell\nexpect 1 Low Road\nexpect Leith\n' + LEAVE, EMU_REXX=1, EMU_PEER='FCONTACT')
        self.assertIn('ASKED ADDRESS 5', out)
        self.run_('menu Edit|Address\ntype ann\nkey Return\nexpect be asked\nkey Return\nkey ^Q\n', EMU_REXX=1)

    def test_pictures(self):
        shutil.copy(os.path.join(os.path.dirname(PRG), 'OVL.IMG'), os.path.join(self.d, 'P.IMG'))
        self.rexx(('PICTURE 100 100 C:\\P.IMG', '1'), '!PICTURE 0 0 C:\\NO.IMG', 'FIT 100 100 400 300', 'EXPORT C:\\P.PDF', end='shot a.ppm\nrexx 0 SAVE C:\\OUT.FDR\nrexx 0 QUIT\n'.replace('rexx 0 QUIT\n', LEAVE))
        self.assertIn(b'/Subtype /Image /Width 20 /Height 18', self.get('P.PDF', None))

    def test_not_a_drawing(self):
        self.put('X.FDR', 'nonsense')
        self.run_('expect not a drawing\nkey Return\nkey ^Q\n', 'X.FDR')


if __name__ == '__main__':
    subprocess.run(['cc', '-O2', '-w', '-o', EMU, *glob.glob(SPASM + '/tests/emu/*.c'), '-lm'], check=True)
    names = [a if '.' in a else 'Tests.' + a for a in sys.argv[3:]]
    del sys.argv[1:]
    try:
        r = unittest.TextTestRunner(verbosity=1).run(unittest.defaultTestLoader.loadTestsFromNames(names or ['Tests'], sys.modules['__main__']))
    finally:
        shutil.rmtree(WORK, True)
    sys.exit(not r.wasSuccessful())
