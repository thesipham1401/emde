"""python tests/test_t32_dump.py     no TRACE32 and no ECU needed; see practice_sim.py for what this can and cannot prove"""
import contextlib
import csv
import io
import pathlib
import re
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
import practice_sim  # noqa: E402
import regdump  # noqa: E402

SCRIPT = HERE.parent / 'tc3xx_dump.cmm'
EXAMPLE = HERE.parent / 'EXAMPLE_dump.txt'
with open(HERE / 'regmap_tc3xx.csv', newline='') as f:
    REGMAP = [(r['name'], int(r['address'], 16), set(r['chips'].split())) for r in csv.DictReader(f)]
ADDRESS = {name: address for name, address, _ in REGMAP}
CHIPS = {'TC33x': 'TC333LP', 'TC33xED': 'TC337DA', 'TC35x': 'TC357TA', 'TC36x': 'TC367DP', 'TC37x': 'TC377TP',
         'TC37xED': 'TC377TX', 'TC38x': 'TC387QP', 'TC38EVOx': 'TC389QP', 'TC39xB': 'TC397XP'}


class FakeChip:
    """Memory that knows which registers a chip has. Everything else is a bus error, and is remembered."""

    def __init__(self, chip='TC37x', cpu=None, up=True, running=False, access=True, broken=(), symbols=(), **values):
        self.map = {a: n for n, a, chips in REGMAP if chip in chips}
        self.cpu, self.up, self.running, self.access = cpu or CHIPS[chip], up, running, access
        self.broken, self.symbols, self.values = set(broken), set(symbols), values
        self.reads, self.violations = [], []

    def read(self, address):
        name = self.map.get(address)
        if not self.access:
            raise practice_sim.TargetError('no run-time access')
        module = name and name.split('_')[0]
        clock_off = name and not name.endswith('_CLC') and self.values.get(f'{module}_CLC', 0) & 2
        if name is None or clock_off:
            self.violations.append(f'{address:08X} {name}')
            raise practice_sim.TargetError('bus error')
        self.reads.append(name)
        if name in self.broken:
            raise practice_sim.TargetError('bus error')
        return self.values.get(name, 0)

    def register(self, name):
        if self.running:
            raise practice_sim.TargetError('running')
        return {'PC': 0x80001234, 'A11': 0x80004321, 'A10': 0x70001000, 'D15': 2, 'PSW': 0x980, 'PCXI': 0}[name]

    def memory(self, symbol):
        return b'log of ' + symbol.encode()


def run(target, files=None):
    files = {} if files is None else files
    p = practice_sim.Practice(SCRIPT, target, files)
    p.run()
    return p, files


def bits(register, **fields):
    layout = next(f for pattern, f in regdump.FIELDS if pattern.match(register))
    value = 0
    for name, low, width in layout:
        v = fields.pop(name, 0)
        assert v < 1 << width
        value |= v << low
    assert not fields, fields
    return value


def spi_failure():
    """Made-up case: QSPI2 to a sensor on CS 3, receive FIFO overflow because the receive DMA channel lost a request."""
    v = {
        'QSPI2_STATUS': bits('QSPI2_STATUS', ERRORFLAGS=0x20, RXFIFOLEVEL=4, SLAVESEL=3),
        'QSPI2_BACON': bits('QSPI2_BACON', LAST=1, LEAD=4, LPRE=1, TRAIL=3, TPRE=1, IDLE=3, IPRE=1, MSB=1, DL=7, CS=3),
        'QSPI2_GLOBALCON': bits('QSPI2_GLOBALCON', EN=1),
        'QSPI2_GLOBALCON1': bits('QSPI2_GLOBALCON1', ERRORENS=0x1FF, TXEN=1, RXEN=1, PT1EN=1),
        'QSPI2_ECON3': bits('QSPI2_ECON3', Q=3, A=1, B=1, C=2, CPH=1),
        'QSPI2_SSOC': bits('QSPI2_SSOC', OEN=1 << 3),
        'SRC_QSPI2_TX': bits('SRC_QSPI2_TX', SRPN=12, SRE=1, TOS=1),
        'SRC_QSPI2_RX': bits('SRC_QSPI2_RX', SRPN=13, SRE=1, TOS=1, IOV=1),
        'SRC_QSPI2_ERR': bits('SRC_QSPI2_ERR', SRPN=40, SRE=1, SRR=1),
        'DMA_TSR12': bits('DMA_TSR12', HTRE=1), 'DMA_TSR13': bits('DMA_TSR13', TRL=1),
        'DMA_CH12_SADR': 0x70002000, 'DMA_CH12_DADR': 0xF0001E64,
        'DMA_CH13_SADR': 0xF0001E90, 'DMA_CH13_DADR': 0x70002040,
        'DMA_CH12_CHCFGR': bits('DMA_CH12_CHCFGR', TREL=32, CHDW=2), 'DMA_CH12_CHCSR': bits('DMA_CH12_CHCSR', TCOUNT=20),
        'DMA_CH13_CHCFGR': bits('DMA_CH13_CHCFGR', TREL=32, CHDW=2), 'DMA_CH13_CHCSR': bits('DMA_CH13_CHCSR', TCOUNT=25),
        'QSPI4_CLC': 3, 'SCU_RSTSTAT': bits('SCU_RSTSTAT', PORST=1),
    }
    v['P02_IOCR0'] = 0x80 << 8 | 0x10 << 16             # P02.1 GPIO output, P02.2 input pull-up
    v['P02_OUT'], v['P02_IN'] = 1 << 1, 1 << 2          # P02.1 drives high and reads low
    v['P02_PDR0'] = 0x1 << 4
    return v


class Script(unittest.TestCase):
    def test_every_chip_reads_each_register_once_and_nothing_else(self):
        optional = {'TC33x': r'P13|P40', 'TC33xED': r'P12|(CPU|SCU_WDTCPU)1', 'TC37xED': r'P22_IOCR12'}
        for chip in CHIPS:
            with self.subTest(chip):
                target = FakeChip(chip)
                p, files = run(target)
                self.assertEqual(target.violations, [])
                self.assertEqual(len(target.reads), len(set(target.reads)))
                expected = {n for n in target.map.values() if not re.match(r'DMA_(TSR|CH)', n)}
                missing = {n for n in expected - set(target.reads) if not re.match(optional.get(chip, '$'), n)}
                self.assertEqual(missing, set())
                self.assertNotIn('ERROR', '\n'.join(files['tc3xx_dump_1.txt']))
                for line in files['tc3xx_dump_1.txt']:
                    if line.startswith('REG '):
                        _, name, address, _ = line.split()
                        self.assertEqual(ADDRESS[name], int(address, 16), line)

    def test_dma_channels_of_every_spi_module(self):
        values = {f'SRC_QSPI{n}_{k}': 1 << 11 | 1 << 10 | 20 * n + (k == 'RX') for n in range(6) for k in ('TX', 'RX')}
        target = FakeChip('TC39xB', **values)
        run(target)
        self.assertEqual(target.violations, [])
        self.assertEqual({n for n in target.reads if n.startswith('DMA_TSR')},
                         {f'DMA_TSR{20 * n + i}' for n in range(6) for i in (0, 1)})
        self.assertIn('DMA_CH101_CHCSR', target.reads)

    def test_dma_channel_number_must_exist(self):
        for channel, read in ((63, True), (64, False), (255, False)):
            target = FakeChip('TC36x', SRC_QSPI0_TX=1 << 11 | channel)
            run(target)
            self.assertEqual((target.violations, f'DMA_CH{channel}_SADR' in target.reads), ([], read))

    def test_interrupt_to_a_cpu_is_not_a_dma_channel(self):
        target = FakeChip(SRC_QSPI0_TX=1 << 10 | 5, SRC_QSPI0_RX=2 << 11 | 5, SRC_QSPI1_TX=5 << 11 | 5)
        run(target)
        self.assertFalse([n for n in target.reads if n.startswith('DMA_CH')])

    def test_modules_without_clock_are_left_alone(self):
        target = FakeChip(QSPI1_CLC=3, DMA_CLC=3, SRC_QSPI0_TX=1 << 11 | 5)
        _, files = run(target)
        self.assertEqual(target.violations, [])
        self.assertIn('SKIP QSPI1 clock off', files['tc3xx_dump_1.txt'])
        self.assertIn('SKIP DMA clock off or not readable', files['tc3xx_dump_1.txt'])
        self.assertIn('QSPI2_STATUS', target.reads)

    def test_read_error_skips_only_the_rest_of_that_module(self):
        target = FakeChip(broken=['QSPI1_STATUS', 'P10_OUT', 'DMA_CLC'], SRC_QSPI0_TX=1 << 11 | 5)
        p, files = run(target)
        self.assertEqual(target.violations, [])
        self.assertNotIn('QSPI1_BACON', target.reads)
        self.assertNotIn('P10_IOCR0', target.reads)
        self.assertNotIn('DMA_TSR5', target.reads)
        for name in ('SRC_QSPI1_ERR', 'QSPI2_STATUS', 'P11_IN'):
            self.assertIn(name, target.reads)
        self.assertRegex(files['tc3xx_dump_1.txt'][-1], r'^END \d+ 3$')
        self.assertIn('could not be read', p.printed[-1])

    def test_not_connected_wrong_chip_or_no_access(self):
        for target, message in ((FakeChip(up=False), 'Attach'), (FakeChip(cpu='TC277TP'), 'not supported'),
                                (FakeChip(running=True, access=False), 'MemAccess')):
            p, files = run(target)
            self.assertIn(message, p.printed[-1])
            self.assertEqual(target.reads, [])
            self.assertEqual(len(files), 1 if message == 'MemAccess' else 0)

    def test_running_ecu(self):
        _, files = run(FakeChip(running=True, symbols=['DetLog_Ram']))
        text = '\n'.join(files['tc3xx_dump_1.txt'])
        self.assertIn('INFO state running', text)
        self.assertNotIn('GPR', text)
        self.assertNotIn('could not be read', text)
        self.assertEqual(list(files), ['tc3xx_dump_1.txt'])

    def test_old_dumps_are_kept_and_detlog_is_saved(self):
        files = {f'tc3xx_dump_{n}.txt': ['old'] for n in range(1, 12)}
        run(FakeChip(symbols=['DetLog_Ram']), files)
        self.assertEqual(files['tc3xx_dump_11.txt'], ['old'])
        self.assertIn('INFO detlog tc3xx_dump_12_detlog.bin', files['tc3xx_dump_12.txt'])
        self.assertEqual(files['tc3xx_dump_12_detlog.bin'], b'log of DetLog_Ram')

    def test_the_script_never_controls_or_changes_the_ecu(self):
        code = '\n'.join(line.split(';')[0] for line in SCRIPT.read_text(encoding='ascii').splitlines())
        code = re.sub(r'"[^"\n]*"', '""', code)
        self.assertIsNone(re.search(r'(?im)^\s*(SYStem\.|Break|Go\b|Step|Data\.Set|D\.S\b|PER\.|Register\.Set|Var\.|FLASH|CORE\.|DO\b|OS\.)', code))
        self.assertEqual(re.findall(r'(?m)^\s*(Data\.\S+)', code), ['Data.SAVE.Binary'])
        self.assertNotIn('RXEXIT', code)


class Decoder(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)

    def save(self, name, lines):
        path = pathlib.Path(self.dir.name) / name
        path.write_text('\n'.join(lines) + '\n', encoding='ascii')
        return str(path)

    def dump(self, name='a.txt', **values):
        return self.save(name, run(FakeChip(**values))[1]['tc3xx_dump_1.txt'])

    def decode(self, *args):
        out, err, old = io.StringIO(), io.StringIO(), sys.argv
        sys.argv = ['regdump.py', *map(str, args)]
        try:
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                code = regdump.main()
        finally:
            sys.argv = old
        return code, out.getvalue() + err.getvalue()

    def test_spi_failure(self):
        code, text = self.decode(self.dump(**spi_failure()))
        self.assertEqual(code, 0)
        for part in ('QSPI2: receive FIFO overflow\n', 'QSPI2: RX request came again', 'DMA channel 13: a request was lost',
                     'P02.1 drives 1 but reads 0', 'PORST pin or power-on', '10.000 MBaud (clock / 20), CPOL 0 CPHA 1, active low',
                     'CS 3, 8 bits, MSB first, lead 100 ns, trail 80 ns, idle 80 ns', 'TX   -> DMA channel 12',
                     'channel 13: 0xF0001E90 -> 0x70002040, 32 bit, 25 left of 32, hardware request off',
                     'ERR  -> CPU0 priority 40, request pending', 'QSPI4 clock off',
                     'not set up: QSPI0, QSPI1, QSPI3'):
            self.assertIn(part, text)
        self.assertIn('5.000 MBaud', self.decode(self.dump(**spi_failure()), '--fqspi', 100)[1])

    def test_clean_dump_has_no_finding(self):
        code, text = self.decode(self.dump())
        self.assertEqual(code, 0)
        self.assertIn('no error flag is set', text)
        self.assertNotIn('  ! ', text)

    def test_other_findings(self):
        _, text = self.decode(self.dump(CPU1_DSTR=1 << 2, CPU1_DEADD=0xF0001E40, CPU2_PSTR=1 << 2, SCU_WDTCPU0_SR=2, SCU_TRAPSTAT=8,
                                        DMA_ME1_ERRSR=1 << 17 | 1 << 20 | 7, QSPI0_STATUS=1 << 4))
        for part in ('CPU1: load bus error (DSTR.LBE), address 0xF0001E40', 'CPU2: fetch bus error (PSTR.FBE)\n',
                     'CPU0 watchdog: overflow', 'trap request: SMUT', 'move engine 1: destination error, SPB bus error, last on channel 7',
                     'transmit FIFO underflow (no interrupt', 'the error interrupt is off'):
            self.assertIn(part, text)

    def test_pin_levels(self):
        # pin 0..3 of P00: push-pull 1/0, open-drain released 1/0, open-drain 0/1, alternate output 1/0
        _, text = self.decode(self.dump(P00_IOCR0=0x80 | 0xC0 << 8 | 0xC0 << 16 | 0x88 << 24, P00_OUT=0b1011, P00_IN=0b0100))
        self.assertEqual(re.findall(r'! (P\S+) drives', text), ['P00.0', 'P00.2'])

    def test_pin_table(self):
        path = self.dump(P15_IOCR8=0x10 << 8, P15_IN=1 << 9, P15_PDISC=1 << 8, P15_PDR1=0x9 << 4, P15_PDR0=0xE << 28)
        code, text = self.decode(path, '--pin', 'P15.9', 'p15.8')
        self.assertEqual(code, 0)
        self.assertRegex(text, r'P15\.9 +input, pull-up +0 +1  TTL, speed grade 2')
        self.assertRegex(text, r'P15\.8 .*IN is not valid')
        self.assertRegex(self.decode(path, '--pin', 'P15.7')[1], r'P15\.7 .*TTL 3\.3 V, speed grade 3')
        self.assertEqual(self.decode(path, '--pin', 'P15')[1].count('\nP15.'), 12)
        code, text = self.decode(path, '--pin', 'P99.1', 'x')
        self.assertEqual((code, text.count('not in this dump')), (1, 2))

    def test_compare(self):
        good = {**spi_failure(), 'QSPI2_STATUS': 0, 'QSPI2_ECON3': bits('QSPI2_ECON3', Q=7, A=1, B=1, C=2, CPH=1), 'P02_IOCR0': 0x10 << 8}
        code, text = self.decode(self.dump('a.txt', **spi_failure()), '--compare', self.dump('b.txt', **good))
        self.assertEqual(code, 0)
        settings, live = text.split('Changes by itself')
        self.assertRegex(settings, r'QSPI2_ECON3\.Q +7 +-> 3')
        self.assertRegex(settings, r'P02\.1 mode +input, pull-up +-> push-pull GPIO output')
        self.assertRegex(live, r'QSPI2_STATUS\.ERRORFLAGS +0 +-> 32')
        same = self.dump('c.txt')
        self.assertEqual(self.decode(same, '--compare', same)[1].count('no difference'), 2)

    def test_damaged_files(self):
        lines = run(FakeChip())[1]['tc3xx_dump_1.txt']
        cases = {'cut': (lines[:200], 'end of the file is missing'), 'line lost': (lines[:50] + lines[51:], 'Ask for the original'),
                 'damaged': (lines[:50] + ['REG P0'] + lines[50:], '1 lines are damaged')}
        for name, (content, message) in cases.items():
            code, text = self.decode(self.save(name, content))
            self.assertEqual(code, 1, name)
            self.assertIn(message, text)
        self.assertEqual(self.decode(self.save('pdf', ['hello']))[0], 2)
        self.assertEqual(self.decode('does_not_exist')[0], 2)
        code, text = self.decode(self.save('mail', ['Hi,', ''] + ['> ' + line + '  ' for line in lines]))
        self.assertEqual(code, 0, text)

    def test_example_is_up_to_date(self):
        self.assertEqual(EXAMPLE.read_text(encoding='ascii').splitlines(), run(FakeChip(**spi_failure()))[1]['tc3xx_dump_1.txt'])


if __name__ == '__main__':
    if sys.argv[1:] == ['--write-example']:
        EXAMPLE.write_text('\n'.join(run(FakeChip(**spi_failure()))[1]['tc3xx_dump_1.txt']) + '\n', encoding='ascii', newline='\n')
    else:
        unittest.main()
