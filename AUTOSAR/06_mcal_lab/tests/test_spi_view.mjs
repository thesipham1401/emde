#!/usr/bin/env node
// test_spi_view.mjs - M3d: the logic of the dashboard's SPI tab (tools/spi_view.mjs). No build, no browser:
//   node tests/test_spi_view.mjs
// The frames below are copied from `build/aurix/app.exe --events` on the reference build of aurix-1 unless a test changes them.
import {
  violNames, frameBits, groupWindows, frameTiming, decodeWindow, matchTrigger, JobTable, LoadStats, niceScale, browserCandidates,
  l9966RegName, tcanRegName,
} from '../tools/spi_view.mjs';

let failed = 0, passed = 0;
const check = (name, ok, detail = '') => {
  if (ok) { passed++; console.log(`PASS  spi_view ${name}`); } else { failed++; console.log(`FAIL  spi_view ${name} ${detail}`); }
};
const eq = (a, b) => JSON.stringify(a) === JSON.stringify(b);

const CHIPS = { chips: [{ name: 'L9966 A', addr: '10b' }, { name: 'L9966 B', addr: '11b' }, { name: 'L9966 C', addr: '11b' }], tcan: { name: 'TCAN2451' } };
const spi = (o) => ({ type: 'spi', cpol: 0, cpha: 0, lsb: 0, cont: 0, halfPeriodNs: 50, tLeadNs: 200, tTrailNs: 50, misoDrivers: 1, viol: 0,
                      slaveRx: 0, slaveRxBits: 0, ...o });
// TCAN2451 read of INT_1 (51h); the answer: INT_GLOBAL 20h (INT_2: PWRON), data 00h
const TCAN = spi({ t: 10059310, t0: 10051110, cs: 0, slave: 'TCAN2451', bits: 16, halfPeriodNs: 250, tLeadNs: 100, tTrailNs: 100, mosi: 0xa200, miso: 0x2000 });
// L9966 A (address 10b) on the shared line: read DIG_IN_STAT (E0h)
const L_READ = spi({ t: 10062920, t0: 10059470, cs: 1, slave: 'L9966#0+L9966#1', bits: 32, cpha: 1, mosi: 0x9e008000, miso: 0xeae08000 });
// the ADC burst: SQNCR_RESULT_1..7 of L9966 A, one 16-bit instruction and seven data words, CS held low by cont
const BURST_MOSI = [0x8e10, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000];
const BURST_MISO = [0xeae1, 0x4000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000];
const BURST = BURST_MOSI.map((m, i) => spi({ t0: 10063320 + (i ? 1800 + (i - 1) * 1600 : 0), t: 10065120 + i * 1600, cs: 1, slave: 'L9966#0+L9966#1',
  bits: 16, cpha: 1, cont: i < 7 ? 1 : 0, mosi: m, miso: BURST_MISO[i] }));
const L_C = spi({ t: 10080220, t0: 10076770, cs: 2, slave: 'L9966#2', bits: 32, cpha: 1, mosi: 0xde018000, miso: 0xeae08000 });

// ---------------------------------------------------------------- frames and windows
check('violNames names each bit', eq(violNames(0), []) && eq(violNames(1 | 4 | 16), ['CS idle short', 'CS lead short', 'SPI mode differs']) &&
      eq(violNames(2 | 8), ['SCLK too fast', 'CS trail short']));
check('frameBits: MSB first, and the lsb flag reverses', eq(frameBits({ bits: 4, mosi: 0b1100, lsb: 0 }, 'mosi'), [1, 1, 0, 0]) &&
      eq(frameBits({ bits: 4, mosi: 0b1100, lsb: 1 }, 'mosi'), [0, 0, 1, 1]));
{
  const w = groupWindows([TCAN, L_READ, ...BURST, L_C]);
  check('groupWindows: one window per single frame, the burst is one window', w.length === 4 && w[2].frames.length === 8 &&
        w[2].mosiBits.length === 128 && w[2].t0 === BURST[0].t0 && w[2].t1 === BURST[7].t, w.map((x) => x.frames.length).join());
  const open = groupWindows(BURST.slice(0, 3));
  check('groupWindows: a burst cut off at the end is an open window', open.length === 1 && open[0].open === true && open[0].frames.length === 3);
  // two lines interleaved: a cont frame on CS1, then a frame on CS0, then the end of CS1's window
  const a = { ...BURST[0] }, b = { ...TCAN, t0: a.t + 10, t: a.t + 100 }, c = { ...BURST[7], t0: a.t + 200, t: a.t + 300 };
  const il = groupWindows([a, b, c]);
  check('groupWindows: lines interleave, each window keeps its own frames', il.length === 2 && il[0].cs === 1 && il[0].frames.length === 2 && il[1].cs === 0);
  const v = groupWindows([spi({ ...BURST[0], viol: 4 }), spi({ ...BURST[7], viol: 8, misoDrivers: 2 })]);
  check('groupWindows: viol is the OR of the frames, drivers the highest', v[0].viol === 12 && v[0].drivers === 2);
}
{
  const t = frameTiming(TCAN, true);
  check('frameTiming CPHA 0: first edge after the lead, bit 0 valid from CS fall, sampled on the leading edge',
        t.s === TCAN.t0 + 100 && t.edges.length === 32 && t.edges[0] === t.s && t.edges[1] === t.s + 250 &&
        t.cells[0].t0 === TCAN.t0 && t.cells[0].tSample === t.s && t.cells[1].t0 === t.s + 250 && t.cells[1].tSample === t.s + 500 &&
        t.cells[15].t1 === TCAN.t, JSON.stringify(t.cells.slice(0, 2)));
  const u = frameTiming(L_READ, true);
  check('frameTiming CPHA 1: valid from the leading edge, sampled on the trailing edge', u.cells[0].t0 === u.s && u.cells[0].tSample === u.s + 50 &&
        u.cells[1].t0 === u.s + 100);
  const inside = frameTiming(BURST[1], false);
  check('frameTiming: a frame inside a window has no lead', inside.s === BURST[1].t0);
}

// ---------------------------------------------------------------- decoders
check('register names', tcanRegName(0x51) === 'INT_1' && tcanRegName(3) === 'DEVICE_ID3' && l9966RegName(0xE0) === 'DIG_IN_STAT' &&
      l9966RegName(0x23) === 'CURR_SRC_CTRL_3' && l9966RegName(0xE7) === 'SQNCR_RESULT_7' && l9966RegName(0x99) === null);
{
  const [w] = groupWindows([TCAN]), d = decodeWindow(w, CHIPS);
  check('TCAN2451 read: register, INT_GLOBAL named, data', d.chip === 'TCAN2451' && d.summary === 'read INT_1 (51h) → 00h' && !d.bad &&
        d.fields.some((f) => f.lane === 'miso' && f.text === 'INT_GLOBAL 20h INT_2'), JSON.stringify(d));
  const wr = decodeWindow(groupWindows([{ ...TCAN, mosi: (0x0C << 9) | 0x100 | 0x84, miso: 0x0004 }])[0], CHIPS);
  check('TCAN2451 write: register and value, the old content on MISO', wr.summary === 'write SBC_CONFIG (0Ch) = 84h' &&
        wr.fields.some((f) => f.text === 'was 04h'), JSON.stringify(wr));
  const e3 = decodeWindow(groupWindows([{ ...TCAN, miso: 0x1000 }])[0], CHIPS);
  check('TCAN2451 INT_GLOBAL.INT_3 is flagged', e3.bad && e3.notes.some((n) => n.includes('INT_3')));
  const w24 = decodeWindow(groupWindows([{ ...TCAN, bits: 24, mosi: 0xa200ab, miso: 0x2000cd }])[0], CHIPS);
  check('TCAN2451 24 bits: the third byte is data 2 / CRC', !w24.bad && w24.fields.filter((f) => f.text.startsWith('data 2 / CRC')).length === 2);
  const w8 = decodeWindow(groupWindows([{ ...TCAN, bits: 8, mosi: 0xa2, miso: 0x20 }])[0], CHIPS);
  check('TCAN2451 wrong length is bad', w8.bad && w8.notes[0].startsWith('8 bits'));
  const off = decodeWindow(groupWindows([{ ...TCAN, misoDrivers: 0, miso: 0xFFFF }])[0], CHIPS);
  check('TCAN2451 not answering: MISO not driven is a problem', off.bad && off.notes.some((n) => n.startsWith('MISO not driven')));
}
{
  const d = decodeWindow(groupWindows([L_READ])[0], CHIPS);
  check('L9966 single read: chip by address on the shared line, register, data', d.chip === 'L9966 A' &&
        d.summary === 'L9966 A: read DIG_IN_STAT (E0h) → 0000' && !d.bad, JSON.stringify(d));
  const c = decodeWindow(groupWindows([L_C])[0], CHIPS);
  check('L9966 C is told apart by its line', c.chip === 'L9966 C' && c.summary.startsWith('L9966 C: read DIG_IN_STAT'), c.summary);
  const b = decodeWindow(groupWindows(BURST)[0], CHIPS);
  check('L9966 burst: register address counts up per data word', b.summary.startsWith('L9966 A: burst read SQNCR_RESULT_1..SQNCR_RESULT_7 (E1h..E7h)') &&
        b.fields.filter((f) => f.lane === 'miso').length === 8 && b.fields.some((f) => f.text === 'SQNCR_RESULT_1 4000') && !b.bad, b.summary);
  // write CURR_SRC_CTRL_1 (21h) = 0073h of chip B (address 11b): instruction C000|2000|1000|210 = F210, parity: 6 ones -> |1
  const ins = 0xF211, data = 0x0073;   // 0073h has 5 ones: odd already
  const wr = decodeWindow(groupWindows([{ ...L_READ, mosi: ((ins << 16) | data) >>> 0, miso: 0xEA210000 + 0x8000 }])[0], CHIPS);
  check('L9966 write: chip B by address 11b, register and value', wr.chip === 'L9966 B' && wr.summary === 'L9966 B: write CURR_SRC_CTRL_1 (21h) = 0073', wr.summary + JSON.stringify(wr.notes));
  const tf = decodeWindow(groupWindows([{ ...L_READ, miso: 0xEBE08000 }])[0], CHIPS);
  check('L9966 TRANS_F = 1 is flagged', tf.bad && tf.transF === 1 && tf.notes.some((n) => n.startsWith('TRANS_F = 1')));
  const par = decodeWindow(groupWindows([{ ...L_READ, mosi: 0x9e018000 }])[0], CHIPS);
  check('L9966 instruction parity error is flagged', par.bad && par.notes.some((n) => n.includes('parity is even')));
  const nobody = decodeWindow(groupWindows([{ ...L_READ, mosi: 0x5e018000, misoDrivers: 0, miso: 0xFFFFFFFF }])[0], CHIPS);
  check('L9966 address 01b on a line without it: nobody answers', nobody.bad && nobody.notes.some((n) => n.startsWith('chip address 01b')), JSON.stringify(nobody.notes));
  const short = decodeWindow(groupWindows([{ ...L_READ, bits: 24, mosi: 0x9e0080, miso: 0xeae080 }])[0], CHIPS);
  check('L9966 short window is flagged', short.bad && short.notes.some((n) => n.startsWith('24 bits')));
  const viol = decodeWindow(groupWindows([{ ...L_READ, viol: 2, misoDrivers: 2 }])[0], CHIPS);
  check('timing violation and contention come first in the notes', viol.bad && viol.notes[0].startsWith('MISO contention') && viol.notes[1] === 'timing: SCLK too fast');
}

// ---------------------------------------------------------------- triggers
check('trigger on a CS line: the first frame of a window', matchTrigger('cs:1', L_READ, { opensWindow: true }) === L_READ.t0 &&
      matchTrigger('cs:0', L_READ, { opensWindow: true }) === null && matchTrigger('cs:1', BURST[3], { opensWindow: false }) === null);
check('trigger on a violation or contention', matchTrigger('viol', L_READ) === null && matchTrigger('viol', { ...L_READ, viol: 4 }) === L_READ.t0 &&
      matchTrigger('viol', { ...L_READ, misoDrivers: 2 }) === L_READ.t0);
check('trigger on TCAN2451 INT_3', matchTrigger('tcanInt3', TCAN, { opensWindow: true }) === null &&
      matchTrigger('tcanInt3', { ...TCAN, miso: 0x1000 }, { opensWindow: true }) === TCAN.t0);
check('trigger on an L9966 TRANS_F or parity error', matchTrigger('l9966Err', L_READ, { opensWindow: true }) === null &&
      matchTrigger('l9966Err', { ...L_READ, miso: 0xEBE08000 }, { opensWindow: true }) === L_READ.t0 &&
      matchTrigger('l9966Err', { ...L_READ, mosi: 0x9e018000 }, { opensWindow: true }) === L_READ.t0 &&
      matchTrigger('l9966Err', BURST[2], { opensWindow: false }) === null);
check('trigger on a DMA error', matchTrigger('dmaErr', { type: 'dma', t: 5, kind: 'end', ch: 4 }) === null &&
      matchTrigger('dmaErr', { type: 'dma', t: 5, kind: 'error', ch: 4 }) === 5);
const job = (o) => ({ type: 'job', t: 10059320, item: 'tcan_status', seq: 0, result: 'ok', latencyNs: 8360, deadlineNs: 1000000, ...o });
check('trigger on a bad job: at the start of its sequence', matchTrigger('jobBad', job({})) === null &&
      matchTrigger('jobBad', job({ latencyNs: 1200000, t: 2000000 })) === 800000 && matchTrigger('jobBad', job({ result: 'missed', latencyNs: 0 })) === 10059320);

// ---------------------------------------------------------------- latency table and load
{
  const items = [{ name: 'tcan_status', seq: 'TcanSeq', periodMs: 10, deadlineNs: 1000000 }, { name: 'l9966_adc', seq: 'PairBurstSeq', periodMs: 100, deadlineNs: 2000000 }];
  const t = new JobTable();
  t.reset(items);
  t.add(job({}));
  t.add(job({ latencyNs: 1500000 }));
  t.add(job({ result: 'failed', latencyNs: 3000000 }));
  t.add(job({ result: 'missed', latencyNs: 0 }));
  const [r, adc] = t.rows();
  check('JobTable counts done (late included), late, failed, missed, last and max', r.done === 2 && r.late === 1 && r.failed === 1 && r.missed === 1 &&
        r.max === 1500000 && r.last === 3000000 && r.bad && adc.done === 0 && !adc.bad, JSON.stringify(t.rows()));
  const u = new JobTable();
  u.restore(t.rows());
  check('JobTable restores from its rows (late page)', eq(u.rows(), t.rows()));
  t.reset(items);
  check('JobTable resets on a comms event', t.rows().every((x) => x.done === 0 && !x.bad) && t.rows().length === 2);
}
{
  const s = new LoadStats();
  s.add({ busPct: 0.28, busPctCs: { 0: 0.08, 1: 0.16, 2: 0.03 }, isrPct: 0.5, spiIsrPct: 0.2 });
  s.add({ busPct: 0.30, busPctCs: { 0: 0.1, 1: 0.2 }, isrPct: 0.1, spiIsrPct: 0.4 });
  const m = s.summary();
  check('LoadStats: windows, last, average, maxima and the lines seen', m.windows === 2 && m.last === 0.3 && Math.abs(m.avg - 0.29) < 1e-9 &&
        m.maxBus === 0.3 && m.maxIsr === 0.5 && m.maxSpiIsr === 0.4 && eq(m.cs, [0, 1, 2]), JSON.stringify(m));
  const r = new LoadStats();
  r.restore(m);
  check('LoadStats restores from its summary', eq(r.summary(), m));
  s.reset();
  check('LoadStats resets', s.summary().windows === 0 && s.summary().avg === null);
}
check('niceScale: 1 % floor, 1-2-5 steps, budget shown only when it fits', eq(niceScale(0.28, 30), { top: 1, budgetShown: false }) &&
      eq(niceScale(13, 30), { top: 20, budgetShown: false }) && eq(niceScale(28, 30), { top: 50, budgetShown: true }) &&
      eq(niceScale(4.6, 5), { top: 10, budgetShown: true }) && niceScale(99, 30).top === 100);

// ---------------------------------------------------------------- --app
{
  const env = { 'ProgramFiles(x86)': 'C:\\PF86', ProgramFiles: 'C:\\PF', LOCALAPPDATA: 'C:\\U\\L' };
  const have = (list) => (p) => list.includes(p);
  const w = browserCandidates('win32', env, have(['C:\\PF86\\Microsoft\\Edge\\Application\\msedge.exe', 'C:\\U\\L\\Google\\Chrome\\Application\\chrome.exe']), 'http://127.0.0.1:1/');
  check('--app on Windows: Edge, then Chrome, then the default browser', w.length === 3 && w[0].cmd === 'C:\\PF86\\Microsoft\\Edge\\Application\\msedge.exe' &&
        eq(w[0].args, ['--app=http://127.0.0.1:1/']) && w[1].cmd.endsWith('chrome.exe') && w[2].cmd === 'cmd' && !w[2].app, JSON.stringify(w));
  const none = browserCandidates('win32', env, have([]), 'u');
  check('--app on Windows without Edge or Chrome: only the default browser', none.length === 1 && eq(none[0].args, ['/c', 'start', '', 'u']));
  const lx = browserCandidates('linux', { PATH: '/usr/bin:/snap/bin' }, have(['/snap/bin/chromium']), 'u');
  check('--app on Linux: a browser on the PATH, then xdg-open', lx.length === 2 && lx[0].cmd === '/snap/bin/chromium' && lx[1].cmd === 'xdg-open');
  const mac = browserCandidates('darwin', {}, have([]), 'u');
  check('--app on macOS: Edge, Chrome, then open', mac.length === 3 && mac[2].cmd === 'open' && eq(mac[2].args, ['u']));
}

console.log(`RESULT spi_view: ${passed}/${passed + failed} passed`);
process.exit(failed ? 1 : 0);
