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


BASE = '''DEBASE 1
T|People|9
F|Name|Text|3|18|
F|Town|Text|0|18|
F|Born|Date|0|11|
F|Friend|Yes/no|0|8|
R|1|Ann Smith|Glasgow|1962-08-15|1
R|2|Bob Jones|Leeds||
R|5|Cat Reid|Glasgow|1970-01-02|
T|Loans|4
F|Thing|Text|1|18|
F|Who|Link|0|18|People
F|Worth|Money|0|10|
F|Pieces|Number|0|8|
F|In all|Formula|0|10|Worth * Pieces
F|State|Choice|0|12|out;back;lost
R|1|Drill|1|45.00|1||out
R|2|Book|1|9.99|3||back
R|3|Tent|2|120.00|1||out
Q|Out now|SELECT Thing, Who, Who.Town FROM Loans WHERE State = 'out'
'''


class Tests(App):
    def setUp(self):
        super().setUp()
        self.put('DEBASE.DEB', BASE)

    def rexx(self, *pairs, **more):             # commands with their answers
        s = ''
        for p in pairs:
            c, want = p if isinstance(p, tuple) else (p, None)
            rc = 0
            if c[0] == '!':
                rc, c = 10, c[1:]
            s += 'rexx %d %s\n' % (rc, c) + ('result %s\n' % want if want is not None else '')
        return self.run_(more.get('before', '') + s + more.get('end', 'rexx 0 QUIT\n'), EMU_REXX=1, limit=20000)

    def base(self, n='DEBASE.DEB'):
        return self.get(n).split('\n')

    def test_look(self):
        for env in (*self.MODES, {'EMU_COLOURS': 256}):
            self.put('DEBASE.DEB', BASE)
            self.put('THEME.INF', 'Dune 3\r\n' if 'EMU_COLOURS' in env else 'Atari 0\r\n')
            self.run_('expect Bob Jones\nclicktext Loans\nidle\nexpect Tent\nshot a.ppm\nkey ^E\nexpect Loans 1\nshot b.ppm\nkey Undo\nkey ^T\nexpect Rename\nshot c.ppm\nkey Undo\n'
                      'key ^U\nexpect in SQL\nshot d.ppm\nkey Undo\nclicktext Out now\nidle\nexpect Leeds\nshot e.ppm\nclicktext People\nidle\nkey ^E\nexpect Drill\nshot f.ppm\nkey Undo\nkey ^Q\n', limit=20000, **env)

    def test_kept(self):                        # what is read is written again
        self.run_('key ^S\nkey ^Q\n')
        a, b = BASE.split('\n'), self.base()
        self.assertEqual([x.split('|')[:4] for x in a], [x.split('|')[:4] for x in b])
        self.assertEqual([x for x in a if x[:1] in 'RQT'], [x for x in b if x[:1] in 'RQT'])

    def test_grid(self):                        # typing into cells, and into the empty line at the end
        self.run_('clicktext Leeds\ntype York\nkey Return\nidle\nexpect York\nkey ^Z\nexpect Leeds\nkey ^Z\nexpect York\nclicktext Loans\nidle\nclicktext Bob Jones\ntype cat\nkey Return\nidle\nexpect Cat Reid\n'
                  'clicktext 120.00\ntype many\nkey Return\nexpect not a number\nkey Return\nkey Esc\nkey ^Q\n')
        s = self.base()
        self.assertIn('R|2|Bob Jones|York||', s)
        self.assertIn('R|3|Tent|5|120.00|1||out', s)

    def test_new_line(self):
        self.run_('near 4 1 Cat Reid\ntype Dora\nkey Return\nidle\nexpect 4 records\nkey ^Q\n')
        self.assertIn('R|9|Dora|||', self.base())

    def test_record(self):                      # the window for one record, and what belongs to it
        self.run_('clicktext Ann Smith\nkey ^E\nexpect Drill\nkey Esc\ntype Ann Brown\nkey Return\nexpect Saved\nkey Undo\nkey ^N\nexpect a new record\ntype Dora\nkey Tab\ntype Perth\nkey Tab\ntype 31.2.1980\nkey Return\n'
                  'expect is not a day\nkey Esc\ntype 3.4.1980\nkey Return\nexpect Here is the next\nkey Undo\nkey ^Q\n')
        s = self.base()
        self.assertIn('R|1|Ann Brown|Glasgow|1962-08-15|1', s)
        self.assertIn('R|9|Dora|Perth|1980-04-03|', s)

    def test_related(self):                     # a double click leads there, and the link back
        self.run_('clicktext Ann Smith\nkey ^E\nidle\nclicktext Drill 2\nidle\nexpect Loans 1\nexpect Ann Smith\nkey Undo\nkey ^Q\n')

    def test_delete(self):                      # one that others lead to is asked about; undo brings back what had no links
        self.run_('clicktext Cat Reid\nkey ^D\nexpect 2 records\nkey ^Z\nexpect 3 records\nclicktext Ann Smith\nkey ^D\nexpect records lead\nkey Return\nidle\nexpect 2 records\nkey ^Q\n')
        s = self.base()
        self.assertIn('R|5|Cat Reid|Glasgow|1970-01-02|', s)
        self.assertIn('R|1|Drill||45.00|1||out', s)

    def test_fields(self):
        self.run_('clicktext Loans\nidle\nkey ^T\nidle\nclicktext New\ntype Note\nkey Return\nidle\nexpect Note\nset 1 1\n'.replace('set 1 1\n', '') + 'clicktext Rename\nidle\nkey Undo\nkey ^Q\n')
        s = self.base()
        self.assertIn('F|Note|Text|0|18|', s)
        self.assertIn('R|1|Drill|1|45.00|1||out|', s)

    def test_ask(self):
        self.run_('key ^U\nidle\nclicktext Write the\nidle\nexpect SELECT * FROM People\nkey Return\nidle\nexpect 3 lines\nkey Undo\nkey ^Q\n')

    def test_sample(self):
        self.run_('menu File|Try with sample\nidle\nexpect Dora Miller\nshot a.ppm\nclicktext Items\nidle\nexpect Null Modem\nshot b.ppm\nclicktext Sales by cust\nidle\nexpect Clyde Boats\nshot c.ppm\nkey ^K\nidle\nshot d.ppm\nkey Undo\nkey ^P\nexpect Headings\nshot e.ppm\nkey Undo\nkey ^Q\n', limit=30000)
        self.assertEqual(self.base(), BASE.split('\n'))
        self.assertIn('T|Customers|6', self.base('SAMPLE.DEB'))

    def test_script(self):
        self.rexx(('TABLES', 'Loans|3'), ('FIELDS Loans', 'State|Choice|out;back;lost'), ('SQL SELECT Name FROM People WHERE Town = \'Leeds\'', 'Bob Jones'), ('VALUE SELECT SUM("In all") FROM Loans', '=194.97'), '!SQL SELECT x FROM People', ('ERROR', 'no field x'),
                  ('GET People 1 Town', '=Glasgow'), ('GET Loans 2', 'In all=29.97'), ('GET main.look', '='), 'PUT People 2 Town=New York', ('GET People 2 Town', '=New York'), '!PUT Loans 1 Who=Nobody', '!PUT Loans 7 Who=Ann',
                  ('ADD Loans Thing=Saw|Who=Bob|Worth=12,5|Pieces=2', '=4'), ('GET Loans 4', 'In all=25.00'), '!ADD Loans Who=Bob', '!ADD People Name=Ann Smith', ('COUNT Loans', '=4'), ('FIND People glas', '5 Cat Reid'),
                  'SHOW "Out now"', ('SHOWN', '=Out now'), ('COUNT', '=2'), ('LIST', 'Thing'), 'SHOW Loans drill', ('COUNT', '=1'), 'DELETE Loans 4', '!DELETE Loans 4', ('SQL UPDATE Loans SET State = \'lost\' WHERE Worth > 100', '=1'),
                  'KEEP "Dear ones" SELECT * FROM People WHERE Friend', ('QUESTIONS', 'Dear ones'), 'SHOW People', 'REPORT C:\\R.TXT All people', 'CHART PIE C:\\P.GEM', 'SAVE', ('SQL DROP TABLE Loans', '=0'), ('TABLES', '=People|3'))
        r = self.get('R.TXT').split('\n')
        self.assertTrue(r[0].startswith('All people'), r)
        self.assertTrue(r[2].startswith('Name       Town'), r)
        self.assertEqual(self.get('P.GEM', None)[:2], b'\xff\xff')
        self.assertIn('Q|Dear ones|SELECT * FROM People WHERE Friend', self.base())

    def test_tables(self):
        self.rexx('SHOW Loans', 'EXPORT C:\\A.CSV', ('IMPORT C:\\A.CSV', '=3'), ('FIELDS A', 'Worth|Money|'), ('GET A 2', 'Who=Ann Smith'))
        rows = self.get('A.CSV').split('\n')
        self.assertEqual(rows[:2], ['Thing,Who,Worth,Pieces,In all,State', '"Drill","Ann Smith",45.00,1,"45.00","out"'])
        self.put('CARS.CSV', 'Make;Doors;Price;Bought;Phone\n"Mini; red";3;1.250,50;3.4.2001;0141 22\nFord;5;900;2004-05-06;0113\n;;;;\n')
        self.rexx(('IMPORT C:\\CARS.CSV', '=2'), ('FIELDS Cars', 'Bought|Date|'), ('GET Cars 1', 'Make=Mini; red'), ('GET Cars 2 Bought', '=2004-05-06'), ('GET Cars 2 Phone', '=0113'), ('IMPORT C:\\CARS.CSV', '=2'), ('COUNT Cars', '=4'))
        self.put('X.DEB', 'nonsense')
        self.rexx('!OPEN C:\\X.DEB', ('COUNT People', '=3'), '!IMPORT C:\\NO.CSV')

    def test_letters(self):
        self.put('L.TXT', 'Dear {Name} of {town},\n{Nothing} on {Today}\n')
        self.rexx('SHOW People', 'LETTERS C:\\OUT.TXT C:\\L.TXT', '!LETTERS C:\\OUT.TXT C:\\R.CSV')
        self.assertEqual(self.get('OUT.TXT'), '\f'.join('Dear %s,\n{Nothing} on 23 December 2026\n' % n for n in ('Ann Smith of Glasgow', 'Bob Jones of Leeds', 'Cat Reid of Glasgow')))

    def test_broken(self):
        self.put('DEBASE.DEB', 'my diary\n')
        self.run_('expect is not a database\nkey Return\nidle\nexpect empty database\nkey ^Q\n')
        self.assertEqual(self.get('DEBASE.DEB'), 'my diary\n')

    def test_new_table(self):
        self.put('DEBASE.DEB', '')
        os.remove(os.path.join(self.d, 'DEBASE.DEB'))
        self.run_('menu Table|New table\nexpect be called\ntype Boats\nkey Return\nidle\nexpect Rename\nkey Undo\nkey ^N\nexpect a new record\ntype Waverley\nkey Return\nexpect Here is\nkey Undo\nkey ^Q\n', multi=False)
        self.assertIn('R|1|Waverley', self.base())

    def test_many(self):                        # 1500 records, sorted and joined
        self.put('DEBASE.DEB', BASE + 'T|Big|1\nF|Name|Text|0|18|\nF|Who|Link|0|18|People\nF|N|Number|0|8|\n' + ''.join('R|%d|Item %d|%d|%d\n' % (i, i * 7919 % 1500, (1, 2, 5)[i % 3], i) for i in range(1, 1501)))
        self.rexx('SHOW Big', ('VALUE SELECT COUNT(*) FROM People p JOIN Big b WHERE p.Name HAS \'ann\'', '=500'), ('VALUE SELECT SUM(N) FROM Big', '=1125750'), end='key ^R\nidle\nexpect Item 419\nshot a.ppm\nrexx 0 QUIT\n')


if __name__ == '__main__':
    subprocess.run(['cc', '-O2', '-w', '-o', EMU, *glob.glob(SPASM + '/tests/emu/*.c'), '-lm'], check=True)
    names = [a if '.' in a else 'Tests.' + a for a in sys.argv[3:]]
    del sys.argv[1:]
    try:
        r = unittest.TextTestRunner(verbosity=1).run(unittest.defaultTestLoader.loadTestsFromNames(names or ['Tests'], sys.modules['__main__']))
    finally:
        shutil.rmtree(WORK, True)
    sys.exit(not r.wasSuccessful())
