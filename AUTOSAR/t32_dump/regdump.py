#!/usr/bin/env python3
"""regdump.py - explains a register dump made by tc3xx_dump.cmm (AURIX TC3xx).

  python regdump.py tc3xx_dump_1.txt                      summary: problems first, then reset, SPI, DMA, cores
  python regdump.py tc3xx_dump_1.txt --pin P02.1 P15      one pin, or all pins of a port
  python regdump.py failed.txt --compare good.txt         what is different between two dumps
  python regdump.py tc3xx_dump_1.txt --fqspi 160          QSPI kernel clock in MHz (default 200), used for baud rate and times

Standard library only. Bit fields are from Infineon's public iLLD register headers.
Exit code: 0 done, 1 the dump is incomplete or has read errors, 2 not a dump file.
"""
import argparse
import re
import sys

# register name pattern -> [(field, lowest bit, width)]
FIELDS = [(re.compile(p + r'$'), f) for p, f in [
    (r'QSPI\d_STATUS', [('ERRORFLAGS', 0, 9), ('TXF', 9, 1), ('RXF', 10, 1), ('PT1F', 11, 1), ('PT2F', 12, 1), ('USRF', 15, 1),
                        ('TXFIFOLEVEL', 16, 3), ('RXFIFOLEVEL', 19, 3), ('SLAVESEL', 22, 4), ('RPV', 26, 1), ('TPV', 27, 1),
                        ('PHASE', 28, 4)]),
    (r'QSPI\d_STATUS1', [('BITCOUNT', 0, 8), ('BRDEN', 28, 1), ('BRD', 29, 1), ('SPDEN', 30, 1), ('SPD', 31, 1)]),
    (r'QSPI\d_BACON', [('LAST', 0, 1), ('IPRE', 1, 3), ('IDLE', 4, 3), ('LPRE', 7, 3), ('LEAD', 10, 3), ('TPRE', 13, 3),
                       ('TRAIL', 16, 3), ('PARTYP', 19, 1), ('UINT', 20, 1), ('MSB', 21, 1), ('BYTE', 22, 1), ('DL', 23, 5),
                       ('CS', 28, 4)]),
    (r'QSPI\d_GLOBALCON', [('TQ', 0, 8), ('SI', 9, 1), ('EXPECT', 10, 4), ('LB', 14, 1), ('DEL0', 15, 1), ('STROBE', 16, 5),
                           ('SRF', 21, 1), ('STIP', 22, 1), ('EN', 24, 1), ('MS', 25, 2), ('AREN', 27, 1), ('CLKSEL', 29, 1)]),
    (r'QSPI\d_GLOBALCON1', [('ERRORENS', 0, 9), ('TXEN', 9, 1), ('RXEN', 10, 1), ('PT1EN', 11, 1), ('PT2EN', 12, 1),
                            ('USREN', 15, 1), ('TXFIFOINT', 16, 2), ('RXFIFOINT', 18, 2), ('PT1', 20, 3), ('PT2', 23, 3),
                            ('TXFM', 26, 2), ('RXFM', 28, 2)]),
    (r'QSPI\d_ECON\d', [('Q', 0, 6), ('A', 6, 2), ('B', 8, 2), ('C', 10, 2), ('CPH', 12, 1), ('CPOL', 13, 1), ('PAREN', 14, 1),
                        ('BE', 30, 2)]),
    (r'QSPI\d_SSOC', [('AOL', 0, 16), ('OEN', 16, 16)]),
    (r'QSPI\d_PISEL', [('MRIS', 0, 3), ('SRIS', 4, 3), ('SCIS', 8, 3), ('SLSIS', 12, 3)]),
    (r'(QSPI\d|DMA)_CLC', [('DISR', 0, 1), ('DISS', 1, 1), ('EDIS', 3, 1)]),
    (r'SRC_QSPI\d_\w+', [('SRPN', 0, 8), ('SRE', 10, 1), ('TOS', 11, 3), ('ECC', 16, 5), ('SRR', 24, 1), ('IOV', 27, 1),
                         ('SWS', 29, 1)]),
    (r'DMA_ME\d_ERRSR', [('LEC', 0, 7), ('SER', 16, 1), ('DER', 17, 1), ('SPBER', 20, 1), ('SRIER', 21, 1), ('RAMER', 24, 1),
                         ('SLLER', 25, 1), ('DLLER', 26, 1)]),
    (r'DMA_ME\d_SR', [('RS', 0, 1), ('WS', 4, 1), ('CH', 16, 7)]),
    (r'DMA_TSR\d+', [('RST', 0, 1), ('HTRE', 1, 1), ('TRL', 2, 1), ('CH', 3, 1), ('ETRL', 4, 1), ('HLTREQ', 8, 1),
                     ('HLTACK', 9, 1)]),
    (r'DMA_CH\d+_CHCFGR', [('TREL', 0, 14), ('BLKM', 16, 3), ('RROAT', 19, 1), ('CHMODE', 20, 1), ('CHDW', 21, 3),
                           ('PATSEL', 24, 3), ('SWAP', 27, 1), ('PRSEL', 28, 1)]),
    (r'DMA_CH\d+_CHCSR', [('TCOUNT', 0, 14), ('LXO', 15, 1), ('WRPS', 16, 1), ('WRPD', 17, 1), ('ICH', 18, 1), ('IPM', 19, 1),
                          ('BUFFER', 22, 1), ('FROZEN', 23, 1)]),
    (r'SCU_RSTSTAT', [('ESR0', 0, 1), ('ESR1', 1, 1), ('SMU', 3, 1), ('SW', 4, 1), ('STM0', 5, 1), ('STM1', 6, 1), ('STM2', 7, 1),
                      ('PORST', 16, 1), ('CB0', 18, 1), ('CB1', 19, 1), ('CB3', 20, 1), ('EVRC', 23, 1), ('EVR33', 24, 1),
                      ('SWD', 25, 1), ('HSMS', 26, 1), ('HSMA', 27, 1), ('STBYR', 28, 1), ('LBPORST', 29, 1), ('LBTERM', 30, 1)]),
    (r'SCU_TRAPSTAT', [('ESR0T', 0, 1), ('ESR1T', 1, 1), ('TRAP2', 2, 1), ('SMUT', 3, 1)]),
    (r'SCU_WDT(S|CPU\d)_SR', [('AE', 0, 1), ('OE', 1, 1), ('IS0', 2, 1), ('DS', 3, 1), ('TO', 4, 1), ('IS1', 5, 1), ('US', 6, 1),
                              ('PAS', 7, 1), ('TCS', 8, 1), ('TCT', 9, 7), ('TIM', 16, 16)]),
    (r'CPU\d_DSTR', [('SRE', 0, 1), ('GAE', 1, 1), ('LBE', 2, 1), ('DRE', 3, 1), ('CRE', 6, 1), ('DTME', 14, 1), ('LOE', 15, 1),
                     ('SDE', 16, 1), ('SCE', 17, 1), ('CAC', 18, 1), ('MPE', 19, 1), ('CLE', 20, 1), ('ALN', 24, 1)]),
    (r'CPU\d_DATR', [('SBE', 3, 1), ('CWE', 9, 1), ('CFE', 10, 1), ('SOE', 14, 1)]),
    (r'CPU\d_PSTR', [('FRE', 0, 1), ('FBE', 2, 1), ('FPE', 12, 1), ('FME', 14, 1)]),
]]
SPI_ERRORS = ['parity error', 'configuration error', 'baud rate error', 'transmit FIFO overflow', 'transmit FIFO underflow',
              'receive FIFO overflow', 'receive FIFO underflow', 'EXPECT time-out: the next data came too late',
              'slave select went inactive too early (slave mode)']
PHASES = ['wait (idle)', 'idle A', 'idle B', 'lead', 'data', 'trail', 'expect', 'lead strobe', 'trail strobe']
RESETS = {'ESR0': 'ESR0 pin', 'ESR1': 'ESR1 pin', 'SMU': 'SMU alarm', 'SW': 'software', 'STM0': 'STM0 compare', 'STM1': 'STM1 compare',
          'STM2': 'STM2 compare', 'PORST': 'PORST pin or power-on', 'CB0': 'debugger (system)', 'CB1': 'debugger (debug reset)',
          'CB3': 'debugger (application)', 'EVRC': 'core voltage', 'EVR33': '3.3 V supply', 'SWD': 'supply watchdog',
          'HSMS': 'HSM (system)', 'HSMA': 'HSM (application)', 'STBYR': 'standby regulator', 'LBPORST': 'LBIST ended by PORST',
          'LBTERM': 'LBIST done'}
TRAPS = {'DSTR': {'SRE': 'scratch range error', 'GAE': 'global address error', 'LBE': 'load bus error', 'DRE': 'local DLMU range error',
                  'CRE': 'cache refill error', 'DTME': 'DTAG MSIST error', 'LOE': 'load overlay error', 'SDE': 'segment difference error',
                  'SCE': 'segment crossing error', 'CAC': 'CSFR access error', 'MPE': 'memory protection error',
                  'CLE': 'context location error', 'ALN': 'alignment error'},
         'DATR': {'SBE': 'store bus error', 'CWE': 'cache writeback error', 'CFE': 'cache flush error', 'SOE': 'store overlay error'},
         'PSTR': {'FRE': 'fetch range error', 'FBE': 'fetch bus error', 'FPE': 'fetch peripheral error', 'FME': 'fetch MSIST error'}}
DMA_ERRORS = {'SER': 'source error', 'DER': 'destination error', 'SPBER': 'SPB bus error', 'SRIER': 'SRI bus error',
              'RAMER': 'RAM error', 'SLLER': 'safe linked list error', 'DLLER': 'linked list error'}
SERVICE = ['CPU0', 'DMA', 'CPU1', 'CPU2', 'CPU3', 'CPU4', 'CPU5']
# these change by themselves while the ECU runs, so a difference means little
LIVE = re.compile(r'(P\d\d_IN|QSPI\d_(STATUS1?|BACON)|DMA_ME\d_SR|DMA_TSR\d+|DMA_CH\d+_(SADR|DADR|CHCSR)|SCU_WDT\w+)$')


class Dump:
    def __init__(self, path):
        with open(path, 'rb') as f:
            data = f.read()
        text = data.decode('utf-16' if data[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8', errors='replace')
        self.path, self.info, self.regs, self.gpr = path, {}, {}, {}
        self.failed, self.skipped, self.notes, self.bad_lines, self.end = [], [], [], [], None
        lines = [line.strip().lstrip('\ufeff> ').rstrip() for line in text.splitlines()]      # "> " when pasted from a mail
        lines = [line for line in lines if line]
        if 'TC3XX_DUMP 1' not in lines:
            raise ValueError('not a file from tc3xx_dump.cmm (no line "TC3XX_DUMP 1")')
        for line in lines[lines.index('TC3XX_DUMP 1') + 1:]:
            word = line.split()
            if re.fullmatch(r'REG \w+ 0x[0-9A-Fa-f]{8} 0x[0-9A-Fa-f]{8}', line):
                self.regs[word[1]] = int(word[3], 16)
            elif re.fullmatch(r'REG \w+ 0x[0-9A-Fa-f]{8} ERROR', line):
                self.failed.append(word[1])
            elif re.fullmatch(r'GPR \w+ 0x[0-9A-Fa-f]{8}', line):
                self.gpr[word[1]] = int(word[2], 16)
            elif word[0] == 'INFO' and len(word) > 1:
                self.info[word[1]] = ' '.join(word[2:])
            elif word[0] == 'SKIP':
                self.skipped.append(line[5:])
            elif word[0] == 'NOTE':
                self.notes.append(line[5:])
            elif re.fullmatch(r'END \d+ \d+', line):
                self.end = int(word[1])
                break
            else:
                self.bad_lines.append(line)

    def complete(self):
        return self.end == len(self.regs) and not self.failed and not self.bad_lines

    @property
    def running(self):
        return self.info.get('state') != 'stopped'

    def fields(self, name):
        """The fields of a register as a dict, or None if it was not read."""
        return split(name, self.regs[name]) if name in self.regs else None


def split(name, value):
    for pattern, fields in FIELDS:
        if pattern.match(name):
            return {f: (value >> low) & ((1 << width) - 1) for f, low, width in fields}
    return {}


# ------------------------------------------------------------------ pins
def pin_mode(code):
    if code & 0x10:
        return ('open-drain ' if code & 8 else 'push-pull ') + ('GPIO output' if not code & 7 else f'alternate output {code & 7}')
    return {0: 'input, no pull', 1: 'input, pull-down', 2: 'input, pull-up'}.get(code & 3, 'input, reserved pull setting')


def pins(dump, port=None):
    """Every pin that the dump describes, as dicts."""
    for name in sorted(dump.regs):
        m = re.match(r'(P\d\d)_IOCR(\d+)$', name)
        if not m or (port and m[1] != port):
            continue
        for i in range(4):
            n = int(m[2]) + i
            pad = dump.regs.get(f'{m[1]}_PDR{n // 8}')

            def bit(register):
                value = dump.regs.get(f'{m[1]}_{register}')
                return None if value is None else (value >> n) & 1
            yield {'port': m[1], 'n': n, 'pin': f'{m[1]}.{n}', 'code': (dump.regs[name] >> (8 * i + 3)) & 0x1F,
                   'in': bit('IN'), 'out': bit('OUT'), 'pdisc': bit('PDISC'), 'esr': bit('ESR'),
                   'pad': None if pad is None else (pad >> (4 * (n % 8))) & 0xF}


def pin_finding(p):
    """A GPIO output whose level is not what it drives."""
    if p['code'] & 0x17 != 0x10 or p['pdisc'] or p['in'] is None or p['out'] is None or p['in'] == p['out']:
        return None
    if p['code'] & 8 and p['out']:
        return None        # open-drain, released: something else may pull it low
    return f"{p['pin']} drives {p['out']} but reads {p['in']}: short, strong load, or another driver on the line?"


def show_pins(dump, wanted):
    ok = True
    print(f"{'pin':8}{'mode':30}{'OUT':>4}{'IN':>4}  {'pad driver':28}remarks")
    for w in wanted:
        m = re.fullmatch(r'P?(\d{1,2})(?:[._](\d{1,2}))?', w.upper())
        found = [p for p in pins(dump, f'P{int(m[1]):02d}') if m[2] is None or p['n'] == int(m[2])] if m else []
        if not found:
            print(f'{w}: not in this dump')
            ok = False
        for p in sorted(found, key=lambda p: p['n']):
            remarks = []
            if p['pdisc']:
                remarks.append('digital input off (PDISC), IN is not valid')
            if p['esr']:
                remarks.append('emergency stop can switch it off (ESR)')
            if pin_finding(p):
                remarks.append('OUT and IN differ')
            pad = '-' if p['pad'] is None else \
                f"{('automotive', 'level code 1', 'TTL', 'TTL 3.3 V')[p['pad'] >> 2]}, speed grade {(p['pad'] & 3) + 1}"
            show = ['-' if v is None else v for v in (p['out'], p['in'])]
            print(f"{p['pin']:8}{pin_mode(p['code']):30}{show[0]:>4}{show[1]:>4}  {pad:28}{'; '.join(remarks)}".rstrip())
    return ok


# ------------------------------------------------------------------- SPI
def divider(dump, n, cs):
    g, e = dump.fields(f'QSPI{n}_GLOBALCON'), dump.fields(f'QSPI{n}_ECON{cs % 8}')
    return (g['TQ'] + 1) * (e['Q'] + 1) * (e['A'] + 1 + e['B'] + e['C']) if g and e else None


def delay(frame, length, prescaler):
    return (frame[length] + 1) * 4 ** frame[prescaler]      # in kernel clocks


def service(dump, name):
    """-> (text, DMA channel or None)"""
    s = dump.fields(name)
    if s is None:
        return 'not read', None
    where = SERVICE[s['TOS']] if s['TOS'] < len(SERVICE) else f"service {s['TOS']}"
    text = f"{where} {'channel' if where == 'DMA' else 'priority'} {s['SRPN']}"
    if not s['SRE']:
        text = 'off' if s['SRPN'] == 0 else text + ', off (SRE = 0)'
    if s['SRR']:
        text += ', request pending'
    return text, s['SRPN'] if where == 'DMA' else None


def show_spi(dump, n, fqspi):
    g = dump.fields(f'QSPI{n}_GLOBALCON')
    if g is None:
        return
    st = dump.fields(f'QSPI{n}_STATUS') or {}
    role = 'master' if g['MS'] == 0 else 'slave'
    phase = PHASES[st['PHASE']] if st.get('PHASE', 99) < len(PHASES) else '?'
    print(f"\nQSPI{n}  {role}, {'enabled' if g['EN'] else 'paused (GLOBALCON.EN = 0)'}, phase {phase}, "
          f"TX FIFO {st.get('TXFIFOLEVEL', '?')}, RX FIFO {st.get('RXFIFOLEVEL', '?')}" + (', LOOP-BACK ON' if g['LB'] else ''))
    f = dump.fields(f'QSPI{n}_BACON')
    active = set()
    if f and dump.regs[f'QSPI{n}_BACON']:
        active.add(f['CS'])
        clocks = [delay(f, *x) for x in (('LEAD', 'LPRE'), ('TRAIL', 'TPRE'), ('IDLE', 'IPRE'))]
        print(f"  last frame  CS {f['CS']}, {f['DL'] + 1} {'bytes' if f['BYTE'] else 'bits'}, {'MSB' if f['MSB'] else 'LSB'} first, " +
              ', '.join(f'{name} {c / fqspi * 1000:.0f} ns' for name, c in zip(('lead', 'trail', 'idle'), clocks)))
    ssoc = dump.fields(f'QSPI{n}_SSOC') or {'OEN': 0, 'AOL': 0}
    for cs in range(16):
        if not (ssoc['OEN'] >> cs & 1 or cs in active):
            continue
        div, e = divider(dump, n, cs), dump.fields(f'QSPI{n}_ECON{cs % 8}')
        if div is None:
            continue
        print(f"  CS {cs:<2}  {fqspi / div:.3f} MBaud (clock / {div}), CPOL {e['CPOL']} CPHA {e['CPH']}, "
              f"{'active high' if ssoc['AOL'] >> cs & 1 else 'active low'}" + (', parity' if e['PAREN'] else '') +
              ('' if ssoc['OEN'] >> cs & 1 else ', CS OUTPUT OFF (SSOC.OEN)'))
    shown = set()
    for kind in ('TX', 'RX', 'ERR', 'PT', 'U'):
        text, channel = service(dump, f'SRC_QSPI{n}_{kind}')
        if text != 'off':
            print(f'  {kind:4} -> {text}')
        c, count, t = (dump.fields(r) for r in (f'DMA_CH{channel}_CHCFGR', f'DMA_CH{channel}_CHCSR', f'DMA_TSR{channel}'))
        if channel is not None and channel not in shown and c and count and t:
            shown.add(channel)
            width = 8 << c['CHDW'] if c['CHDW'] < 6 else '?'
            print(f"          channel {channel}: 0x{dump.regs.get(f'DMA_CH{channel}_SADR', 0):08X} -> "
                  f"0x{dump.regs.get(f'DMA_CH{channel}_DADR', 0):08X}, {width} bit, {count['TCOUNT']} left of {c['TREL']}, "
                  f"hardware request {'on' if t['HTRE'] else 'off'}" + (', HALTED' if t['HLTACK'] else ''))


# -------------------------------------------------------------- findings
def findings(dump):
    out = []
    for n in range(6):
        st, enable = dump.fields(f'QSPI{n}_STATUS'), dump.fields(f'QSPI{n}_GLOBALCON1')
        if st and st['ERRORFLAGS']:
            for b, text in enumerate(SPI_ERRORS):
                if st['ERRORFLAGS'] >> b & 1:
                    silent = enable and not enable['ERRORENS'] >> b & 1
                    out.append(f'QSPI{n}: {text}' + (' (no interrupt: not enabled in GLOBALCON1.ERRORENS)' if silent else ''))
            err = dump.fields(f'SRC_QSPI{n}_ERR')
            if err and not err['SRE']:
                out.append(f'QSPI{n}: the error interrupt is off (SRC SRE = 0), so an interrupt-driven driver does not see these errors')
        st1 = dump.fields(f'QSPI{n}_STATUS1')
        if st1 and st1['SPD']:
            out.append(f'QSPI{n}: spike detected on the line')
        if st1 and st1['BRD']:
            out.append(f'QSPI{n}: baud rate deviation detected')
        for kind in ('TX', 'RX', 'ERR', 'PT', 'U'):
            s = dump.fields(f'SRC_QSPI{n}_{kind}')
            if s and s['IOV']:
                out.append(f'QSPI{n}: {kind} request came again before the first one was served (IOV)')
    for me in (0, 1):
        e = dump.fields(f'DMA_ME{me}_ERRSR')
        errors = [text for f, text in DMA_ERRORS.items() if e and e[f]]
        if errors:
            out.append(f"DMA move engine {me}: {', '.join(errors)}, last on channel {e['LEC']}")
    for name in dump.regs:
        if name.startswith('DMA_TSR') and dump.fields(name)['TRL']:
            out.append(f'DMA channel {name[7:]}: a request was lost (TRL)')
    for name in dump.regs:
        m = re.match(r'SCU_WDT(S|CPU\d)_SR$', name)
        if m:
            who = 'safety watchdog' if m[1] == 'S' else f'{m[1]} watchdog'
            w = dump.fields(name)
            out += [f'{who}: {text}' for f, text in (('OE', 'overflow: it was not served in time'),
                                                     ('AE', 'access error: wrong password or wrong access')) if w[f]]
    for core in range(6):
        for reg, names in TRAPS.items():
            f = dump.fields(f'CPU{core}_{reg}') or {}
            bits = [f'{text} ({reg}.{b})' for b, text in names.items() if f.get(b)]
            if bits:
                where = f", address 0x{dump.regs[f'CPU{core}_DEADD']:08X}" if reg != 'PSTR' and f'CPU{core}_DEADD' in dump.regs else ''
                out.append(f"CPU{core}: {', '.join(bits)}{where}")
    t = dump.fields('SCU_TRAPSTAT') or {}
    out += [f'trap request: {b}' for b, v in t.items() if v]
    out += [f for f in map(pin_finding, pins(dump)) if f]
    return out


def header(dump):
    i = dump.info
    print(f"{i.get('cpu', '?')}, {i.get('state', '?')}, {i.get('date', '')} {i.get('time', '')}, {len(dump.regs)} registers")
    if dump.end is None:
        print('WARNING: the end of the file is missing. Ask for the complete file.')
    elif dump.end != len(dump.regs):
        print(f'WARNING: the script wrote {dump.end} registers, but {len(dump.regs)} are in this file. Ask for the original file.')
    if dump.bad_lines:
        print(f'WARNING: {len(dump.bad_lines)} lines are damaged, the first is: {dump.bad_lines[0][:70]}')
    if dump.failed:
        print('WARNING: could not be read: ' + ', '.join(dump.failed) + ' (the rest of that module was skipped)')
    if dump.running:
        print('Taken while the ECU was running: the registers are not all from the same moment.')


def summary(dump, fqspi):
    header(dump)
    print('\nLook at this first')
    found = findings(dump)
    for f in found:
        print('  ! ' + f)
    if not found:
        print('  no error flag is set in the registers of this dump')
    print('  Flags can be old: they stay until the software clears them.')
    r = dump.fields('SCU_RSTSTAT')
    if r is not None:
        print(f"\nReset  SCU_RSTSTAT 0x{dump.regs['SCU_RSTSTAT']:08X}: " +
              (', '.join(RESETS[b] for b, v in r.items() if v) or 'no bit set (already cleared by the software?)'))
    unused = [n for n in range(6) if f'QSPI{n}_GLOBALCON' in dump.regs and not dump.fields(f'QSPI{n}_GLOBALCON')['EN'] and
              not dump.regs.get(f'QSPI{n}_BACON') and not dump.regs.get(f'QSPI{n}_SSOC')]
    for n in range(6):
        if n not in unused:
            show_spi(dump, n, fqspi)
    if unused:
        print('\nClock on, but not set up: ' + ', '.join(f'QSPI{n}' for n in unused))
    if any(re.match(r'QSPI\d_BACON', n) for n in dump.regs):
        print(f'\nBaud rates and times assume a QSPI kernel clock of {fqspi:g} MHz. Change it with --fqspi.')
    if dump.gpr:
        print(f"\nCore {dump.info.get('core', '?').rstrip('.')}  " + '  '.join(f'{n} 0x{v:08X}' for n, v in dump.gpr.items()))
        print('  Only if it stopped at the start of a trap handler: D15 = TIN, A11 = return address.')
    if dump.skipped or dump.notes:
        print()
    for s in dump.skipped:
        print('Not read: ' + s)
    for s in dump.notes:
        print('Note: ' + s)
    if 'detlog' in dump.info:
        print(f"DET log saved in {dump.info['detlog']}: read it with detlog.py")
    print('\nPins: add --pin P02.1 or --pin P02')


def compare(dump, good):
    for d in (dump, good):
        print(f'{d.path}: ', end='')
        header(d)
    if dump.info.get('cpu') != good.info.get('cpu'):
        print('WARNING: different chips')
    config, live = [], []
    pin_a, pin_b = ({p['pin']: p for p in pins(d)} for d in (dump, good))
    for pin in sorted(set(pin_a) & set(pin_b), key=lambda p: (p[:3], int(p[4:]))):
        a, b = pin_a[pin], pin_b[pin]
        for key, target, show in (('code', config, pin_mode), ('out', live, str), ('in', live, str), ('pad', config, str),
                                  ('pdisc', config, str), ('esr', config, str)):
            if a[key] != b[key]:
                label = {'code': 'mode', 'out': 'OUT', 'in': 'IN', 'pad': 'pad driver code', 'pdisc': 'PDISC', 'esr': 'ESR'}[key]
                target.append((f'{pin} {label}', show(b[key]), show(a[key])))
    for name in dump.regs:
        if name not in good.regs or dump.regs[name] == good.regs[name] or re.match(r'P\d\d_(IOCR|OUT|IN|PDR|PDISC|ESR)', name):
            continue
        target = live if LIVE.match(name) else config
        a, b = dump.fields(name), good.fields(name)
        rows = [(f'{name}.{f}', str(b[f]), str(a[f])) for f in a if a[f] != b[f] and f not in ('SRR', 'ECC')]
        if not a:
            rows = [(name, f'0x{good.regs[name]:08X}', f'0x{dump.regs[name]:08X}')]
        target += rows
    for title, rows in (('Settings and error flags', config), ('Changes by itself while the ECU runs', live)):
        print(f'\n{title}')
        width = max([len(r[1]) for r in rows] + [4])
        if rows:
            print(f"  {'':28}{'good':{width}}    this dump")
        for name, b, a in rows:
            print(f'  {name:28}{b:{width}} -> {a}')
        if not rows:
            print('  no difference')
    for title, one, other in (('this dump', dump, good), ('the good dump', good, dump)):
        only = [n for n in one.regs if n not in other.regs]
        if only:
            print(f"\nOnly in {title}: {', '.join(only[:12])}" + (f' and {len(only) - 12} more' if len(only) > 12 else ''))


def main():
    ap = argparse.ArgumentParser(description='Explains a register dump made by tc3xx_dump.cmm.')
    ap.add_argument('dump')
    ap.add_argument('--pin', nargs='+', metavar='P02.1')
    ap.add_argument('--compare', metavar='GOOD_DUMP')
    ap.add_argument('--fqspi', type=float, default=200.0, metavar='MHZ')
    a = ap.parse_args()
    if a.fqspi <= 0:
        ap.error('--fqspi must be above 0')
    try:
        dump = Dump(a.dump)
        good = Dump(a.compare) if a.compare else None
    except (OSError, ValueError) as e:
        print(f'{a.dump}: {e}', file=sys.stderr)
        return 2
    ok = dump.complete()
    if good:
        compare(dump, good)
        ok = ok and good.complete()
    elif a.pin:
        header(dump)
        print()
        ok = show_pins(dump, a.pin) and ok
    else:
        summary(dump, a.fqspi)
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
