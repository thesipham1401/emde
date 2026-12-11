// spi_view.mjs - the logic of the dashboard's SPI tab (M3d): CS windows, bit timing, protocol decoders for the board's chips,
// triggers, the latency table and the load statistics. No DOM code: the page (tools/dashboard.html), the bridge
// (tools/dashboard_state.mjs) and tests/test_spi_view.mjs import it. Design: docs/2026-12-11-m3d-dashboard-spi-tab-design.md.
//
// Chip facts, each from the model that the lab runs (and that model's data sheet):
//   TCAN2451-Q1 SLLSFO8C 8.3.9 (vmcu/dev_tcan2451.c): MSB first, ADDRESS[6:0] R/W (1 = write), one data byte, or two with BYTE_CNT = 1
//     or CRC_EN = 1 (24 bits); SDO: INT_GLOBAL during the command byte (INT_1 40h, INT_2 20h, INT_3 10h), then the read data or, on a
//     write, the previous content.
//   L9966 DS12459 Rev 10 13.4 (vmcu/dev_l9966.c): 16-bit words with odd parity; instruction word: chip address [15:14], W/R [13],
//     CLK_MON [12] (1 = one frame, 0 = burst), register address [11:4]; data word: parity [15], data [14:0]. SDO word 0: [15:14] not
//     driven, [13:9] 10101b, TRANS_F [8] (the previous transfer was invalid), [7:0] the echoed address; then the data words. A burst
//     counts the register address up by one per data word.

// ---------------------------------------------------------------- frames and windows
export const VIOL = [
  [1, 'CS idle short'], [2, 'SCLK too fast'], [4, 'CS lead short'], [8, 'CS trail short'], [16, 'SPI mode differs'],
];
export function violNames(mask) { return VIOL.filter(([b]) => (mask & b) !== 0).map(([, n]) => n); }

// the bits of a frame's word in the order they went over the wire
export function frameBits(f, which) {
  const v = (which === 'miso' ? f.miso : f.mosi) >>> 0, out = [];
  for (let i = 0; i < f.bits; i++) out.push(f.lsb ? (v >>> i) & 1 : (v >>> (f.bits - 1 - i)) & 1);
  return out;
}

// CS windows: consecutive frames on one line, up to and including a frame with cont 0. frames in time order.
export function groupWindows(frames) {
  const out = [], open = new Map();
  for (const f of frames) {
    let w = open.get(f.cs);
    if (!w) {
      w = { cs: f.cs, slave: f.slave, t0: f.t0, t1: f.t, frames: [], mosiBits: [], misoBits: [], viol: 0, drivers: 0 };
      open.set(f.cs, w);
    }
    w.frames.push(f);
    w.t1 = f.t;
    w.mosiBits.push(...frameBits(f, 'mosi'));
    w.misoBits.push(...frameBits(f, 'miso'));
    w.viol |= f.viol || 0;
    w.drivers = Math.max(w.drivers, f.misoDrivers ?? 1);
    if (!f.cont) { open.delete(f.cs); out.push(w); }
  }
  for (const w of open.values()) out.push({ ...w, open: true });
  return out.sort((a, b) => a.t0 - b.t0);
}

// the lab model's edge placement: first SCLK edge tLeadNs after the start of a window's first frame (at the start of a later one);
// bit i: leading edge s + 2i hp, trailing edge s + (2i+1) hp. CPHA 0: valid from the trailing edge before it (bit 0: the frame
// start), sampled on its leading edge; CPHA 1: valid from its leading edge, sampled on its trailing edge.
export function frameTiming(f, first) {
  const hp = f.halfPeriodNs, s = f.t0 + (first ? f.tLeadNs : 0), cells = [], edges = [];
  for (let k = 0; k < 2 * f.bits; k++) edges.push(s + k * hp);
  for (let i = 0; i < f.bits; i++) {
    if (f.cpha) cells.push({ t0: s + 2 * i * hp, t1: s + (2 * i + 2) * hp, tSample: s + (2 * i + 1) * hp });
    else cells.push({ t0: i === 0 ? f.t0 : s + (2 * i - 1) * hp, t1: s + (2 * i + 1) * hp, tSample: s + 2 * i * hp });
  }
  if (cells.length) cells[cells.length - 1].t1 = Math.max(cells[cells.length - 1].t1, f.t);
  return { s, hp, cells, edges, end: f.t };
}

// ---------------------------------------------------------------- decoders
const hex = (v, digits) => v.toString(16).toUpperCase().padStart(digits, '0');
const bitsToInt = (bits, from, n) => { let v = 0; for (let i = 0; i < n; i++) v = v * 2 + (bits[from + i] ?? 0); return v; };
const oddParity = (w) => { let n = 0; for (let v = w; v; v >>>= 1) n += v & 1; return (n & 1) === 1; };

const TCAN_REGS = { 0x08: 'REV_ID', 0x09: 'SPI_CONFIG', 0x0A: 'CRC_CNTL', 0x0B: 'CRC_POLY_SET', 0x0C: 'SBC_CONFIG', 0x0D: 'VREG_CONFIG1',
  0x0F: 'SCRATCH_PAD', 0x13: 'WD_CONFIG_1', 0x14: 'WD_CONFIG_2', 0x15: 'WD_INPUT_TRIG', 0x16: 'WD_RST_PULSE', 0x28: 'RSRT_CNTR',
  0x50: 'INT_GLOBAL', 0x51: 'INT_1', 0x52: 'INT_2', 0x53: 'INT_3', 0x56: 'INT_EN_1', 0x57: 'INT_EN_2', 0x58: 'INT_EN_3' };
export function tcanRegName(a) { return a <= 7 ? `DEVICE_ID${a}` : TCAN_REGS[a] || `reg ${hex(a, 2)}h`; }
export function tcanGlobalNames(g) { return [[0x40, 'INT_1'], [0x20, 'INT_2'], [0x10, 'INT_3']].filter(([b]) => g & b).map(([, n]) => n); }

const L_SINGLE = { 0x01: 'GEN_STATUS', 0x02: 'DEV_V', 0x03: 'HW_REV', 0x04: 'DEV_ID', 0x30: 'SWITCH_ROUTE', 0x31: 'DWT_VOLT_SRC_LSF_CTRL',
  0x33: 'DIG_IN_STAT_LTC', 0x34: 'GTM_TO_SENT_ROUTE_1_2', 0x35: 'GTM_TO_SENT_ROUTE_3_4', 0x36: 'ACTIVE_DISCHARGE_LSF_CTRL', 0x40: 'WAK_MSK',
  0x41: 'SLEEP_CONFIG', 0x42: 'WAK_CONFIG', 0x43: 'SOFT_RST_CMD', 0x51: 'VRS', 0x80: 'SQNCR_INT_MSK_FLG', 0x81: 'SC_CONF', 0x82: 'ADC_TIMING',
  0x83: 'SC_RESULT', 0xD0: 'SQNCR_CTRL', 0xDF: 'SQNCR_RSLT_COPY_CMD', 0xE0: 'DIG_IN_STAT' };
// the register name, null when the chip has no such register (it rejects the access)
export function l9966RegName(a) {
  if (L_SINGLE[a]) return L_SINGLE[a];
  if (a >= 0x21 && a <= 0x2F) return `CURR_SRC_CTRL_${a - 0x20}`;
  if (a >= 0xC1 && a <= 0xCF) return `SQNCR_CMD_${a - 0xC0}`;
  if (a >= 0xE1 && a <= 0xEF) return `SQNCR_RESULT_${a - 0xE0}`;
  return null;
}

function decodeTcan(win) {
  const n = win.mosiBits.length, notes = [], fields = [], driven = win.drivers > 0;
  if (n !== 16 && n !== 24) notes.push(`${n} bits: the TCAN2451 takes 16 or 24 and ignores this window (INT_3.SPIERR)`);
  if (n < 16) return { chip: 'TCAN2451', summary: `${n}-bit window`, fields, bad: true, notes };
  const cmd = bitsToInt(win.mosiBits, 0, 8), addr = cmd >> 1, write = cmd & 1, d1 = bitsToInt(win.mosiBits, 8, 8);
  const g = bitsToInt(win.misoBits, 0, 8), r1 = bitsToInt(win.misoBits, 8, 8), name = `${tcanRegName(addr)} (${hex(addr, 2)}h)`;
  fields.push({ lane: 'mosi', bit0: 0, bits: 8, text: `${write ? 'W' : 'R'} ${name}` });
  fields.push({ lane: 'mosi', bit0: 8, bits: 8, text: write ? `${hex(d1, 2)}h` : 'filler' });
  if (driven) {
    const names = tcanGlobalNames(g);
    fields.push({ lane: 'miso', bit0: 0, bits: 8, text: `INT_GLOBAL ${hex(g, 2)}h${names.length ? ' ' + names.join(' ') : ''}`, bad: (g & 0x10) !== 0 });
    fields.push({ lane: 'miso', bit0: 8, bits: 8, text: write ? `was ${hex(r1, 2)}h` : `${hex(r1, 2)}h` });
    if (g & 0x10) notes.push('INT_GLOBAL.INT_3: the chip has flagged an SPI or CRC error (read INT_3, 53h)');
  } else notes.push('MISO not driven: the chip did not answer (off, in Restart, or not selected)');
  if (n >= 24) {
    fields.push({ lane: 'mosi', bit0: 16, bits: 8, text: `data 2 / CRC ${hex(bitsToInt(win.mosiBits, 16, 8), 2)}h` });
    if (driven) fields.push({ lane: 'miso', bit0: 16, bits: 8, text: `data 2 / CRC ${hex(bitsToInt(win.misoBits, 16, 8), 2)}h` });
  }
  const summary = write ? `write ${name} = ${hex(d1, 2)}h` : `read ${name}${driven ? ` → ${hex(r1, 2)}h` : ''}`;
  return { chip: 'TCAN2451', summary, fields, bad: notes.length > 0, notes };
}

// the chips on a line ("L9966#0+L9966#1") with their names and addresses from the chips event
function l9966OnLine(slave, chips) {
  return slave.split('+').map((s) => {
    const m = /^L9966#(\d+)$/.exec(s);
    if (!m) return null;
    const c = chips && chips.chips ? chips.chips[Number(m[1])] : null;
    return { idx: Number(m[1]), name: c ? c.name : s, addr: c ? parseInt(c.addr, 2) : null };
  }).filter(Boolean);
}

function decodeL9966(win, chips) {
  const n = win.mosiBits.length, notes = [], fields = [], driven = win.drivers > 0;
  if (n < 16) return { chip: 'L9966', summary: `${n}-bit window`, fields, bad: true, notes: [`${n} bits: an L9966 frame has at least 32`] };
  const words = Math.floor(n / 16), ins = bitsToInt(win.mosiBits, 0, 16);
  const ca = ins >> 14, write = (ins >> 13) & 1, single = (ins >> 12) & 1, reg = (ins >> 4) & 0xFF;
  const onLine = l9966OnLine(win.slave, chips), chip = onLine.find((c) => c.addr === ca);
  const chipName = chip ? chip.name : 'L9966';
  if (!chip && onLine.length && onLine.every((c) => c.addr !== null)) notes.push(`chip address ${ca.toString(2).padStart(2, '0')}b: no chip on CS${win.cs} has it, nobody answers`);
  if (n < 32) notes.push(`${n} bits: an L9966 frame has at least 32`);
  if (n % 16) notes.push(`${n} bits: not a whole number of 16-bit words, the chip drops the window`);
  if (single && n !== 32 && !write) notes.push(`CLK_MON = 1 (one frame) but ${n} bits: the chip takes 32`);
  if (!oddParity(ins)) notes.push('instruction word parity is even: the chip ignores the access');
  const regName = (a) => `${l9966RegName(a) || `reg ${hex(a, 2)}h`} (${hex(a, 2)}h)`;
  if (l9966RegName(reg) === null) notes.push(`register ${hex(reg, 2)}h does not exist: the chip rejects the access`);
  fields.push({ lane: 'mosi', bit0: 0, bits: 16, text: `${chipName} ${write ? 'W' : 'R'}${single ? '' : ' burst'} ${regName(reg)}`, bad: !oddParity(ins) });
  let transF = 0, answered = false;
  if (driven) {
    const m0 = bitsToInt(win.misoBits, 0, 16), fixed = (m0 >> 9) & 0x1F;
    answered = fixed === 0x15;
    transF = (m0 >> 8) & 1;
    if (answered) {
      fields.push({ lane: 'miso', bit0: 0, bits: 16, text: `TRANS_F ${transF} echo ${hex(m0 & 0xFF, 2)}h`, bad: transF === 1 });
      if (transF) notes.push('TRANS_F = 1: the chip found the previous transfer invalid');
    } else notes.push('MISO word 0 lacks the 10101b pattern: no L9966 answered this window');
  } else notes.push('MISO not driven: no chip answered (not in NORMAL, or no chip with this address)');
  const datas = [];
  for (let i = 1; i < words; i++) {
    const a = single ? reg : (reg + i - 1) & 0xFF, mw = bitsToInt(win.mosiBits, i * 16, 16), sw = bitsToInt(win.misoBits, i * 16, 16);
    const mOk = oddParity(mw), sOk = oddParity(sw);
    if (!mOk) notes.push(`MOSI data word ${i} parity is even`);
    fields.push({ lane: 'mosi', bit0: i * 16, bits: 16, text: write ? `${l9966RegName(a) || hex(a, 2) + 'h'} = ${hex(mw & 0x7FFF, 4)}` : `${hex(mw, 4)}`, bad: !mOk });
    if (answered) {
      if (!sOk) notes.push(`MISO data word ${i} parity is even`);
      fields.push({ lane: 'miso', bit0: i * 16, bits: 16, text: `${l9966RegName(a) || hex(a, 2) + 'h'} ${hex(sw & 0x7FFF, 4)}`, bad: !sOk });
      datas.push(hex(sw & 0x7FFF, 4));
    }
  }
  const lastReg = single ? reg : (reg + Math.max(words - 2, 0)) & 0xFF;
  const target = single || words <= 2 ? regName(reg) : `${l9966RegName(reg) || hex(reg, 2) + 'h'}..${l9966RegName(lastReg) || hex(lastReg, 2) + 'h'} (${hex(reg, 2)}h..${hex(lastReg, 2)}h)`;
  const summary = write ? `${chipName}: write ${target} = ${hex(bitsToInt(win.mosiBits, 16, 16) & 0x7FFF, 4)}`
    : `${chipName}: ${single ? 'read' : 'burst read'} ${target}${datas.length ? ' → ' + datas.join(' ') : ''}`;
  return { chip: chipName, summary, fields, bad: notes.length > 0, notes, transF };
}

// the protocol decode of a CS window, chosen by the chips on its line
export function decodeWindow(win, chips) {
  let d;
  if (win.slave === 'TCAN2451') d = decodeTcan(win);
  else if (/^L9966#\d/.test(win.slave)) d = decodeL9966(win, chips);
  else {
    const n = win.mosiBits.length;
    d = { chip: win.slave, summary: `${n} bits MOSI ${hex(bitsToInt(win.mosiBits, 0, Math.min(n, 32)), Math.ceil(Math.min(n, 32) / 4))}h`, fields: [], bad: false, notes: [] };
  }
  const v = violNames(win.viol);
  if (v.length) { d.notes.unshift(`timing: ${v.join(', ')}`); d.bad = true; }
  if (win.drivers > 1) { d.notes.unshift(`MISO contention: ${win.drivers} chips drive the line`); d.bad = true; }
  return d;
}

// ---------------------------------------------------------------- triggers
export const TRIGGERS = [
  ['viol', 'timing violation or MISO contention'], ['tcanInt3', 'TCAN2451 INT_GLOBAL.INT_3 (SPI/CRC error)'],
  ['l9966Err', 'L9966 TRANS_F or parity error'], ['dmaErr', 'DMA error'], ['jobBad', 'job late, failed or missed'],
];
// the time to put the trigger mark at, or null. ctx.opensWindow: the frame is the first of its CS window (spi events only).
export function matchTrigger(kind, ev, ctx = {}) {
  if (kind.startsWith('cs:')) return ev.type === 'spi' && ev.cs === Number(kind.slice(3)) && ctx.opensWindow !== false ? ev.t0 : null;
  switch (kind) {
    case 'viol': return ev.type === 'spi' && ((ev.viol || 0) !== 0 || ev.misoDrivers > 1) ? ev.t0 : null;
    case 'tcanInt3':
      return ev.type === 'spi' && ev.slave === 'TCAN2451' && ev.misoDrivers > 0 && ev.bits >= 8 && ctx.opensWindow !== false &&
             ((frameBits(ev, 'miso').slice(0, 8).reduce((v, b) => v * 2 + b, 0)) & 0x10) !== 0 ? ev.t0 : null;
    case 'l9966Err': {
      if (ev.type !== 'spi' || !/^L9966#/.test(ev.slave) || ev.bits < 16) return null;
      const mo = frameBits(ev, 'mosi'), mi = frameBits(ev, 'miso');
      for (let i = 0; i + 16 <= ev.bits; i += 16) if (!oddParity(bitsToInt(mo, i, 16))) return ev.t0;
      if (ctx.opensWindow !== false && ev.misoDrivers > 0) {
        const m0 = bitsToInt(mi, 0, 16);
        if (((m0 >> 9) & 0x1F) === 0x15 && ((m0 >> 8) & 1)) return ev.t0;
      }
      return null;
    }
    case 'dmaErr': return ev.type === 'dma' && ev.kind === 'error' ? ev.t : null;
    case 'jobBad':
      return ev.type === 'job' && (ev.result !== 'ok' || ev.latencyNs > ev.deadlineNs) ? Math.max(0, ev.t - (ev.latencyNs || 0)) : null;
    default: return null;
  }
}

// ---------------------------------------------------------------- latency table and load statistics
export class JobTable {
  constructor() { this.reset([]); }
  reset(items) {
    this.order = items.map((i) => i.name);
    this.map = new Map(items.map((i) => [i.name, { name: i.name, seq: i.seq, periodMs: i.periodMs, deadlineNs: i.deadlineNs,
      done: 0, late: 0, failed: 0, missed: 0, last: null, max: 0 }]));
  }
  add(ev) {
    let r = this.map.get(ev.item);
    if (!r) {
      r = { name: ev.item, seq: '', periodMs: null, deadlineNs: ev.deadlineNs, done: 0, late: 0, failed: 0, missed: 0, last: null, max: 0 };
      this.map.set(ev.item, r);
      this.order.push(ev.item);
    }
    if (ev.result === 'ok') {
      r.done++;
      if (ev.latencyNs > ev.deadlineNs) r.late++;
      r.last = ev.latencyNs;
      r.max = Math.max(r.max, ev.latencyNs);
    } else if (ev.result === 'missed') r.missed++;
    else { r.failed++; r.last = ev.latencyNs; }
  }
  rows() { return this.order.map((n) => { const r = this.map.get(n); return { ...r, bad: r.late + r.failed + r.missed > 0 }; }); }
  restore(rows) { this.order = rows.map((r) => r.name); this.map = new Map(rows.map((r) => { const { bad, ...rest } = r; return [r.name, { ...rest }]; })); }
}

export class LoadStats {
  constructor() { this.reset(); }
  reset() { this.n = 0; this.sum = 0; this.maxBus = 0; this.maxIsr = 0; this.maxSpiIsr = 0; this.last = null; this.cs = new Set(); }
  add(ev) {
    this.n++;
    this.sum += ev.busPct;
    this.maxBus = Math.max(this.maxBus, ev.busPct);
    this.maxIsr = Math.max(this.maxIsr, ev.isrPct);
    this.maxSpiIsr = Math.max(this.maxSpiIsr, ev.spiIsrPct);
    this.last = ev;
    for (const k of Object.keys(ev.busPctCs || {})) this.cs.add(Number(k));
  }
  summary() {
    return { windows: this.n, last: this.last ? this.last.busPct : null, avg: this.n ? this.sum / this.n : null, maxBus: this.maxBus,
             maxIsr: this.maxIsr, maxSpiIsr: this.maxSpiIsr, cs: [...this.cs].sort((a, b) => a - b) };
  }
  restore(s) {
    this.reset();
    this.n = s.windows; this.sum = s.avg === null ? 0 : s.avg * s.windows; this.maxBus = s.maxBus; this.maxIsr = s.maxIsr;
    this.maxSpiIsr = s.maxSpiIsr; this.cs = new Set(s.cs); this.last = s.last === null ? null : { busPct: s.last };
  }
}

// the top of a load chart's y axis: the next 1, 2, 5 x 10^n above the data (at least 1 %); the budget line is drawn when it fits
export function niceScale(max, budget) {
  const want = Math.max(max * 1.1, 1);
  let top = 1e-3;
  for (let p = -3; p <= 3; p++) {
    const c = [1, 2, 5].map((m) => m * 10 ** p).find((v) => v >= want - 1e-12);
    if (c !== undefined) { top = c; break; }
  }
  top = Math.min(top, 100);
  return { top, budgetShown: budget <= top };
}

// ---------------------------------------------------------------- dashboard.mjs --app
// the commands that open url in an Edge or Chrome app window, then the default browser; exists(path) checks a file
export function browserCandidates(platform, env, exists, url) {
  const app = `--app=${url}`, out = [];
  if (platform === 'win32') {
    const roots = [env['ProgramFiles(x86)'], env.ProgramFiles, env.LOCALAPPDATA].filter(Boolean);
    for (const exe of ['Microsoft\\Edge\\Application\\msedge.exe', 'Google\\Chrome\\Application\\chrome.exe']) {
      for (const r of roots) { const p = `${r}\\${exe}`; if (exists(p)) { out.push({ cmd: p, args: [app], app: true }); break; } }
    }
    out.push({ cmd: 'cmd', args: ['/c', 'start', '', url], app: false });
  } else if (platform === 'darwin') {
    out.push({ cmd: 'open', args: ['-na', 'Microsoft Edge', '--args', app], app: true });
    out.push({ cmd: 'open', args: ['-na', 'Google Chrome', '--args', app], app: true });
    out.push({ cmd: 'open', args: [url], app: false });
  } else {
    const dirs = (env.PATH || '').split(':').filter(Boolean);
    for (const name of ['microsoft-edge', 'google-chrome', 'chromium']) {
      const d = dirs.find((x) => exists(`${x}/${name}`));
      if (d) out.push({ cmd: `${d}/${name}`, args: [app], app: true });
    }
    out.push({ cmd: 'xdg-open', args: [url], app: false });
  }
  return out;
}
