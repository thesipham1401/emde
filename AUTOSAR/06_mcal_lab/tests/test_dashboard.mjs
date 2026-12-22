#!/usr/bin/env node
// test_dashboard.mjs - smoke test of tools/dashboard.mjs with the reference drivers.
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, the chips panel data and the sensor command (aurix-1), an unknown command,
// the datasheet pages and a restart; the SPI tab (M3d): /spi_view.mjs, the comms, spi, job and load events, the late-page memory;
// the Timeline tab (integration lab I1): /timeline_view.mjs, the page markup, the late-page memory of the OS events.
import { spawn, spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { resetState, remember, snapshot } from '../tools/dashboard_state.mjs';

const ROOT = dirname(dirname(fileURLToPath(import.meta.url)));
const i = process.argv.indexOf('--flavor');
const flavor = i > 0 ? process.argv[i + 1] : 'aurix';
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');
let failed = 0, passed = 0;
const check = (name, ok, detail = '') => {
  if (ok) { passed++; console.log(`PASS  dashboard ${name}`); } else { failed++; console.log(`FAIL  dashboard ${name} ${detail}`); }
};

// the bridge's memory for late-joining pages, fed with synthetic power and boot events (the app of this suite never powers off)
{
  const types = () => snapshot().map((e) => e.type);
  const power = () => snapshot().filter((e) => e.type === 'power');
  const history = () => snapshot().find((e) => e.type === 'history').events;
  resetState();
  remember({ type: 'meta', t: 0 });
  remember({ type: 'boot', t: 0, n: 1 });
  check('snapshot: a page joining while the MCU is on sees no power event', power().length === 0 && types()[0] === 'meta', types().join(','));
  remember({ type: 'power', t: 1000, state: 'off', source: 'TCAN2451', text: 'VCC1 off in Sleep' });
  remember({ type: 'partner', t: 2000, dom1: 5000, rec: 5000, dom2: 5000 });
  const off = power();
  check('snapshot: a page joining while the MCU is off sees it off, marked as a snapshot item',
        off.length === 1 && off[0].state === 'off' && off[0].snap === true && off[0].text === 'VCC1 off in Sleep', JSON.stringify(off));
  check('snapshot: the late page also gets the boot count and the power-off in its history',
        history().some((e) => e.type === 'boot' && e.n === 1) && history().some((e) => e.type === 'power' && e.state === 'off') &&
        history().some((e) => e.type === 'partner'), JSON.stringify(history().map((e) => e.type)));
  check('snapshot: the power item comes before the history, so the page knows it is off before it replays', types().indexOf('power') < types().indexOf('history'));
  remember({ type: 'power', t: 3000, state: 'on', source: 'TCAN2451', text: 'VCC1 back' });
  check('snapshot: a power-on event alone does not end the off state (the boot does)', power().length === 1);
  remember({ type: 'boot', t: 3100, n: 2 });
  const hist = history();
  check('snapshot: after the boot a joining page sees the MCU on and the boot count 2', power().length === 0 &&
        hist.filter((e) => e.type === 'boot').map((e) => e.n).join() === '1,2', JSON.stringify(hist.map((e) => e.type + (e.n || ''))));
  remember({ type: 'power', t: 4000, state: 'off', source: 'x', text: 'again' });
  resetState();   // a restart of the program
  check('snapshot: a restart forgets the off state', power().length === 0 && types().length === 1 && types()[0] === 'history');
}

// the SPI tab's memory for a late page (M3d): comms, statistics and the newest bus events, synthetic
{
  const find = (t) => snapshot().find((e) => e.type === t);
  resetState();
  remember({ type: 'meta', t: 0 });
  check('snapshot: no SPI items before any SPI traffic (SPC58, or before Comms_Init)', !find('comms') && !find('spiStats') && !find('busHistory'));
  const items = [{ name: 'tcan_status', seq: 'TcanSeq', periodMs: 10, deadlineNs: 1000000 }];
  remember({ type: 'comms', t: 5, windowMs: 10, busBudgetPct: 30, spiIsrBudgetPct: 5, items });
  for (let i = 0; i < 4500; i++) remember({ type: 'spi', t: 100 + i, t0: 99 + i, cs: 0, slave: 'TCAN2451', bits: 16, cont: 0, mosi: i, miso: 0, viol: 0 });
  for (let i = 0; i < 3; i++) remember({ type: 'job', t: 200 + i, item: 'tcan_status', seq: 0, result: i === 2 ? 'missed' : 'ok', latencyNs: 1000 * (i + 1), deadlineNs: 1000000 });
  remember({ type: 'load', t: 300, windowNs: 10000000, busPct: 0.28, busPctCs: { 0: 0.28 }, isrPct: 0, spiIsrPct: 0 });
  const types = snapshot().map((e) => e.type), bus = find('busHistory').events, st = find('spiStats');
  check('snapshot: comms, spiStats and busHistory come after the history, in that order',
        types.indexOf('history') < types.indexOf('comms') && types.indexOf('comms') < types.indexOf('spiStats') && types.indexOf('spiStats') < types.indexOf('busHistory'), types.join(','));
  check('snapshot: busHistory keeps the newest 4000 frames and every job and load event, in arrival order',
        bus.filter((e) => e.type === 'spi').length === 4000 && bus.find((e) => e.type === 'spi').mosi === 500 &&
        bus.filter((e) => e.type === 'job').length === 3 && bus[bus.length - 1].type === 'load', `${bus.length}`);
  check('snapshot: spiStats counts every job and load window', st.jobs[0].done === 2 && st.jobs[0].missed === 1 && st.jobs[0].max === 2000 &&
        st.load.windows === 1 && st.load.maxBus === 0.28, JSON.stringify(st));
  remember({ type: 'comms', t: 400, windowMs: 10, busBudgetPct: 30, spiIsrBudgetPct: 5, items });
  check('snapshot: a new comms event (Comms_Init after a reboot) starts the statistics again', find('spiStats').jobs[0].done === 0 && find('spiStats').load.windows === 0);
  resetState();
}

// the Timeline tab's memory for a late page (integration lab I1): osMeta, the last osStats and the newest OS events, synthetic
{
  const find = (t) => snapshot().find((e) => e.type === t);
  resetState();
  check('snapshot: no OS items for an app without the OS', !find('osMeta') && !find('osHistory'));
  const meta = { type: 'osMeta', t: 400, tickNs: 1000000, windowNs: 10000000, tasks: [{ name: 'T', prio: 1, sched: 'FULL', act: 1 }], isrs: [], runnables: [] };
  remember(meta);
  for (let i = 0; i < 7000; i++) remember({ type: 'task', t: 1000 + i, id: 0, ev: i % 2 ? 'end' : 'start' });
  remember({ type: 'oserr', t: 9000, service: 'ActivateTask', error: 'E_OS_LIMIT', text: 'T' });
  remember({ type: 'osStats', t: 9500, tasks: [], isrs: [], runs: [], load: { windows: 0, max: 0, avg: 0 }, errors: 1 });
  const types = snapshot().map((e) => e.type), h = find('osHistory').events;
  check('snapshot: osMeta, then osStats, then osHistory', types.indexOf('osMeta') < types.indexOf('osStats') && types.indexOf('osStats') < types.indexOf('osHistory'));
  check('snapshot: osHistory keeps the newest 6000 OS events, oldest first', h.length === 6000 && h[h.length - 1].type === 'oserr' && h[0].t < h[1].t, String(h.length));
  check('snapshot: an OS error is in the log history too', find('history').events.some((e) => e.type === 'oserr'));
  remember({ ...meta, t: 20000 });
  check('snapshot: a new osMeta (StartOS again) starts the OS history again', find('osHistory').events.length === 0 && !find('osStats'));
  // I4: the start-up comes before StartOS, so a late page needs it from the bridge: ecumHistory, before osMeta
  resetState();
  check('snapshot: no ecumHistory without EcuM', !find('ecumHistory'));
  remember({ type: 'ecumMeta', t: 0, configured: 1, lists: { Zero: [], One: ['Mcu.Init'], Two: ['Rte.Start'] } });
  remember({ type: 'ecum', t: 0, list: 'One', item: 'Mcu.Init', ns: 0, ok: 1 });
  remember(meta);
  remember({ type: 'ecum', t: 500, list: 'Two', item: 'Rte.Start', ns: 50, ok: 1 });
  const eh = find('ecumHistory'), ty = snapshot().map((e) => e.type);
  check('snapshot: ecumHistory before osMeta, with StartOS between the lists',
        ty.indexOf('ecumHistory') < ty.indexOf('osMeta') && eh.startOs === 400 && eh.items.map((x) => x.afterStartOS).join() === 'false,true',
        JSON.stringify(eh));
  // I6: the Modes log spans boots, so a late page needs it from the bridge too: modesHistory
  resetState();
  check('snapshot: no modesHistory before a mode event', !find('modesHistory'));
  remember({ type: 'bswm', t: 10, ev: 'rule', rule: 'R_Kl15Off', result: 'TRUE' });
  remember({ type: 'bswm', t: 10, ev: 'mode', port: 'P_Kl15', mode: 0, text: '0' });
  remember({ type: 'power', t: 20, state: 'off', text: 'x' });
  check('snapshot: modesHistory has the rule and the power off, not the mode',
        JSON.stringify(find('modesHistory').events.map((m) => m.text)) === JSON.stringify(['rule R_Kl15Off TRUE', 'VCC1 off: the ECU sleeps']), JSON.stringify(find('modesHistory')));
  resetState();
}

const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', '--flavor', flavor, '--ref'], { cwd: ROOT, encoding: 'utf-8' });
if (b.status !== 0) { console.log(b.stdout, b.stderr); process.exit(1); }

const bridge = spawn(process.execPath, [join(ROOT, 'tools', 'dashboard.mjs'), '--flavor', flavor, '--port', '0', '--no-build'],
                     { cwd: ROOT, stdio: ['ignore', 'pipe', 'inherit'] });
const timer = setTimeout(() => { console.log('FAIL  dashboard timed out'); bridge.kill(); process.exit(1); }, 90000);   // the scenario build takes a while

const url = await new Promise((resolve) => {
  let out = '';
  bridge.stdout.on('data', (d) => { out += d; const m = /http:\/\/127\.0\.0\.1:\d+\//.exec(out); if (m) resolve(m[0]); });
});
check('listens on 127.0.0.1', url.startsWith('http://127.0.0.1:'));

const page = await fetch(url);
const pageText = await page.text();
check('serves the page', page.status === 200 && pageText.includes('MCAL lab dashboard'));
check('page links to the datasheets (shown for AURIX only)', pageText.includes('href="/datasheet/"') && pageText.includes("'sheets').hidden"));
// the generated benches keep the TCAN2451 off the wire (R3b-1), so the app sends no TCAN row: check that the page has one to draw
check('chips panel has a TCAN2451 row for mode, nINT and nRST', pageText.includes('chip-TCAN2451-mode') &&
      pageText.includes('chip-TCAN2451-${s}') && pageText.includes('ev.tcan') && pageText.includes('nINT ${ev.nint}, nRST ${ev.nrst}'));

if (flavor === 'aurix') {
  const sheetIndex = await fetch(url + 'datasheet/');
  check('serves the datasheet index of the variant set', sheetIndex.status === 200 &&
        (await sheetIndex.text()).includes(`<code>${flavor}-1</code>`));
  const sheet = await fetch(url + 'datasheet/requirements.html');
  check('serves a datasheet page', sheet.status === 200 && (await sheet.text()).includes('Requirements'));
  const gone = await fetch(url + 'datasheet/lsbc.html');
  check('serves no LSBC page any more', gone.status === 404, String(gone.status));
  const outside = await Promise.all(['datasheet/..%2Fapp.exe', 'datasheet/%2e%2e/app.exe', 'datasheet/nope.html']
    .map((p) => fetch(url + p).then((r) => r.status)));
  check('refuses paths outside the datasheet pages', outside.every((s) => s === 404), outside.join(','));
} else {
  // SPC58 has no SPI board: no datasheets
  const sheetIndex = await fetch(url + 'datasheet/');
  check('serves no datasheets for a flavour without an SPI board', sheetIndex.status === 404, String(sheetIndex.status));
}

// read the event stream until a predicate matches
const stream = (await fetch(url + 'events')).body.getReader();
const decoder = new TextDecoder();
let buf = '';
async function waitFor(pred) {
  for (;;) {
    let n;
    while ((n = buf.indexOf('\n\n')) >= 0) {
      const chunk = buf.slice(0, n); buf = buf.slice(n + 2);
      if (chunk.startsWith('data: ')) { const ev = JSON.parse(chunk.slice(6)); if (pred(ev)) return ev; }
    }
    const { value, done } = await stream.read();
    if (done) return null;
    buf += decoder.decode(value, { stream: true });
  }
}

const lib = await fetch(url + 'spi_view.mjs');
const libText = await lib.text();
check('serves the SPI tab logic as JavaScript', lib.status === 200 && lib.headers.get('content-type').startsWith('text/javascript') &&
      libText.includes('export function decodeWindow'));
check('page has the SPI tab: tab button, analyzer, decode table, load charts, latency table, and imports /spi_view.mjs',
      ['id="tabSpi"', 'id="la"', 'id="winTable"', 'id="loadBus"', 'id="loadIsr"', 'id="latTable"', 'id="trigKind"', "from '/spi_view.mjs'"].every((k) => pageText.includes(k)) &&
      pageText.includes("$('tabSpi').hidden = ev.flavor !== 'aurix'"));
const tlLib = await fetch(url + 'timeline_view.mjs');
check('serves the Timeline tab logic as JavaScript', tlLib.status === 200 && tlLib.headers.get('content-type').startsWith('text/javascript') &&
      (await tlLib.text()).includes('export class Timeline'));
check('page has the Timeline tab: a hidden tab button shown at osMeta, the chart, the tables, and imports /timeline_view.mjs',
      ['id="tabTl" hidden', 'id="tl"', 'id="tlTasks"', 'id="tlIsrs"', 'id="tlRuns"', 'id="tlErrs"', 'id="tlLocks"', 'id="tlData"', 'id="tlStacks"', 'id="tlStackRam"', 'id="tlStartup"', 'id="tlModes"', "case 'bswm': case 'ecumDown': case 'osDown': case 'modesHistory': tlEvent(ev)", "case 'ecumMeta': case 'ecum': case 'ecumHistory': tlEvent(ev)", "from '/timeline_view.mjs'",
       "case 'osMeta': $('tabTl').hidden = false"].every((k) => pageText.includes(k)));

const meta = await waitFor((e) => e.type === 'meta');
check('sends the register and pin metadata', meta && meta.flavor === flavor && meta.periphs.length > 0 && meta.pins.length > 0);
const early = [];   // what comes between meta and the first Gpt notification: the board's chips and their state
const gpt = await waitFor((e) => { early.push(e); return e.type === 'gpt'; });
check('relays Gpt notifications (paced at x1)', gpt && gpt.t >= 10e6);

const chips = early.find((e) => e.type === 'chips');
if (flavor === 'aurix') {
  check('sends the three L9966 and the three sensors of aurix-1', chips && chips.chips.length === 3 && chips.sensors.length === 3 &&
        chips.chips.map((c) => c.addr).join() === '10b,11b,11b' &&
        chips.sensors.map((s) => `${s.name}:${s.kind}:${s.min}..${s.max}`).join() === 'BrakeSw:switch:0..1,CoolantTemp:ntc:-40..150,PedalPos:pot:0..5000',
        JSON.stringify(chips));
  const states = early.filter((e) => e.type === 'chip' && typeof e.idx === 'number');
  const tcan = early.find((e) => e.type === 'chip' && e.idx === 'TCAN2451');
  // the application's Comms_Init (M3c) has brought the board up before the snapshot: RST and SYNC high, every chip in NORMAL
  check('sends each chip in NORMAL with RST and SYNC high (brought up by the Comms app)', states.length === 3 &&
        states.every((s) => s.mode === 'NORMAL' && s.rst === 1 && s.sync === 1 && s.int === 1), JSON.stringify(states));
  check('sends the TCAN2451 in Standby with nINT low and nRST high', tcan && tcan.mode === 'Standby' && tcan.nint === 0 && tcan.nrst === 1, JSON.stringify(tcan));
  // the partner node: the bench always has a TJA1463 node on the CAN bus of a board with a TCAN2451; a variant's partner only plans a wake
  check('sends the TJA1463 partner node, with no planned wake on aurix-1', chips && chips.partner && chips.partner.name === 'TJA1463' &&
        chips.partner.wupAtMs === null, JSON.stringify(chips && chips.partner));
  check('page has the Partner ECU wake-up button that sends wup', pageText.includes('Partner ECU: send wake-up') &&
        pageText.includes("post({ cmd: 'wup' })") && pageText.includes('partnerWup'));
  // the MCU off/boot display: the app of this suite never sleeps, so the events come from the synthetic stream above; what the page does
  // with them (setMcu, the log lines) needs a browser DOM and is not run here; only the element it switches is looked for
  check('page has the "MCU off" element the power and boot events switch', pageText.includes('id="mcu" hidden>MCU off<'));
  const comms = early.find((e) => e.type === 'comms');
  check('sends the comms event: the four traffic items in table order and the budgets', comms && comms.windowMs === 10 && comms.busBudgetPct === 30 &&
        comms.spiIsrBudgetPct === 5 && comms.items.map((i) => `${i.name}:${i.seq}:${i.periodMs}:${i.deadlineNs}`).join() ===
        'tcan_status:TcanSeq:10:1000000,l9966_inputs:PairSeq:10:1000000,l9966_c_inputs:CSeq:10:1000000,l9966_adc:PairBurstSeq:100:2000000', JSON.stringify(comms));
  const frame = await waitFor((e) => e.type === 'spi');   // live: the frames before the page came are in its busHistory
  check('sends spi frames with the viol mask (0 on the reference build)', frame && frame.viol === 0 && typeof frame.misoDrivers === 'number', JSON.stringify(frame));
  const temp = early.find((e) => e.type === 'sensor' && e.name === 'CoolantTemp');
  check('sends each sensor value at the start', temp && temp.value === 25);
  const r = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'sensor', name: 'CoolantTemp', value: 85 }) });
  const set = await waitFor((e) => e.type === 'sensor' && e.name === 'CoolantTemp');
  check('sensor command changes the sensor', r.status === 204 && set && set.value === 85);
  await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'sensor', name: 'CoolantTemp', value: 200 }) });
  const w = await waitFor((e) => e.type === 'warn' && e.text.startsWith('sensor CoolantTemp'));
  check('a value outside the range is refused with a warning', w && w.text === 'sensor CoolantTemp: 200 is outside -40..150', w && w.text);
  const job = await waitFor((e) => e.type === 'job');
  check('relays the job events of the Comms app', job && job.result === 'ok' && job.latencyNs < job.deadlineNs, JSON.stringify(job));
  const load = await waitFor((e) => e.type === 'load');
  check('relays the load events (bus load per 10 ms window)', load && load.windowNs === 10000000 && load.busPct > 0 && load.busPct < 30, JSON.stringify(load));
} else {
  check('a lab board sends no chips', chips === undefined);
  check('a board without SPI sends no comms or spi events', !early.some((e) => e.type === 'comms' || e.type === 'spi'));
}

if (flavor === 'aurix') {
  // wup: a valid pattern now; wup <dom1> <rec> <dom2>: a test pattern; both are acknowledged with a partner event
  const w1 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'wup' }) });
  const p1 = await waitFor((e) => e.type === 'partner');
  check('wup command makes the partner send a valid wake-up pattern (5, 5, 5 us)', w1.status === 204 && p1 &&
        p1.dom1 === 5000 && p1.rec === 5000 && p1.dom2 === 5000, JSON.stringify(p1));
  const w2 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'wup', dom1: 300, rec: 7000, dom2: 900 }) });
  const p2 = await waitFor((e) => e.type === 'partner');
  check('wup <dom1> <rec> <dom2> sends the test pattern as given', w2.status === 204 && p2 &&
        p2.dom1 === 300 && p2.rec === 7000 && p2.dom2 === 900, JSON.stringify(p2));
  for (const body of ['{"cmd":"wup","dom1":300}', '{"cmd":"wup","dom1":-1,"rec":1,"dom2":1}', '{"cmd":"wup","dom1":1.5,"rec":1,"dom2":1}',
                      '{"cmd":"wup","dom1":0,"rec":1,"dom2":1}', '{"cmd":"wup","dom1":100000001,"rec":1,"dom2":1}',
                      '{"cmd":"wup","dom1":"5","rec":1,"dom2":1}', '{"cmd":"wup","x":1}']) {
    const r = await fetch(url + 'cmd', { method: 'POST', body }).catch(() => ({ status: 'no answer' }));
    check(`bad wup ${body} is refused`, r.status === 400, `got ${r.status}`);
  }
} else {
  // an SPC58 bench has no TCAN2451 on the wire, so no CAN bus: the program answers a wup with a warning and sends nothing
  const rw = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'wup' }) });
  const warn = await waitFor((e) => e.type === 'warn' && e.text.startsWith('wup:'));
  check('wup on a board with no CAN bus is answered with a warning', rw.status === 204 && warn && warn.text === 'wup: the board has no CAN bus',
        warn && warn.text);
}

const sw = meta.board.find((x) => x.kind === 'switch');
const r1 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'switch', pin: sw.pin, closed: true }) });
const swEv = await waitFor((e) => e.type === 'switch');
check('switch command reaches the program', r1.status === 204 && swEv && swEv.pin === sw.pin && swEv.closed === true);

const r2 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'format-disk' }) });
check('unknown command is refused', r2.status === 400);

// a body that parses to a non-object must be answered with 400 and must not kill the bridge
let r3 = null;
try { r3 = await fetch(url + 'cmd', { method: 'POST', body: 'null' }); } catch (e) { r3 = { status: `no answer (${e.cause?.code || e.message})` }; }
check('null command body is refused with 400', r3.status === 400, `got ${r3.status}`);
let alive = false;
try { alive = (await fetch(url, { signal: AbortSignal.timeout(3000) })).status === 200; } catch { /* bridge is gone */ }
check('bridge still answers after the bad body', alive);
for (const body of ['3', '"x"', '[]', '{"cmd":"switch","pin":"","closed":true}', '{"cmd":"speed","x":-1}',
                    '{"cmd":"sensor","name":"PedalPos","value":1.5}', '{"cmd":"sensor","name":"a b","value":1}']) {
  const r = await fetch(url + 'cmd', { method: 'POST', body }).catch(() => ({ status: 'no answer' }));
  check(`bad command ${body} is refused`, r.status === 400, `got ${r.status}`);
}

// another web page must not be able to drive the program
const evil = await fetch(url + 'cmd', { method: 'POST', headers: { origin: 'http://evil.example' }, body: JSON.stringify({ cmd: 'pause' }) });
check('foreign Origin is refused with 403', evil.status === 403, `got ${evil.status}`);
const own = await fetch(url + 'cmd', { method: 'POST', headers: { origin: new URL(url).origin }, body: JSON.stringify({ cmd: 'speed', x: 1 }) });
check('own Origin is accepted', own.status === 204, `got ${own.status}`);

// a page joining late gets the snapshot: meta first, then the history replay
{
  const late = (await fetch(url + 'events')).body.getReader();
  let lb = '';
  const types = [];
  const until = flavor === 'aurix' ? 'busHistory' : 'history';
  const items = [];
  while (!types.includes(until)) {
    const { value, done } = await late.read();
    if (done) break;
    lb += decoder.decode(value, { stream: true });
    let n;
    while ((n = lb.indexOf('\n\n')) >= 0) {
      const c = lb.slice(0, n); lb = lb.slice(n + 2);
      if (c.startsWith('data: ')) { const e = JSON.parse(c.slice(6)); types.push(e.type); items.push(e); }
    }
  }
  late.cancel();
  check('late-joining page gets meta first and a history', types[0] === 'meta' && types.includes('history'), types.join(','));
  if (flavor === 'aurix') {
    check('late-joining page gets the chips right after meta', types[1] === 'chips', types.join(','));
    const st = items.find((e) => e.type === 'spiStats'), bh = items.find((e) => e.type === 'busHistory');
    check('late-joining page gets comms, spiStats and the bus history with frames', types.includes('comms') && st && st.jobs.length === 4 &&
          st.jobs.every((r) => r.done > 0 && !r.bad) && bh && bh.events.some((e) => e.type === 'spi') && bh.events.some((e) => e.type === 'job'),
          JSON.stringify(st));
  }
}

await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'restart' }) });
const again = await waitFor((e) => e.type === 'restart');
const meta2 = again && await waitFor((e) => e.type === 'meta');
check('restart runs the program again', !!meta2);

stream.cancel();
bridge.kill();

// a planted-fault scenario (M4): the bridge builds and runs it, the page gets its title and symptom right after meta, never its faults
if (flavor === 'aurix') {
  const bad = spawnSync(process.execPath, [join(ROOT, 'tools', 'dashboard.mjs'), '--scenario', '1', '--ref'], { cwd: ROOT, encoding: 'utf-8' });
  check('--scenario refuses --ref (the scenario fixes the build)', bad.status === 2 && bad.stderr.includes('--scenario takes'), bad.stderr);
  const sb = spawn(process.execPath, [join(ROOT, 'tools', 'dashboard.mjs'), '--scenario', '8', '--port', '0'], { cwd: ROOT, stdio: ['ignore', 'pipe', 'inherit'] });
  const surl = await new Promise((resolve) => {
    let out = '';
    sb.stdout.on('data', (d) => { out += d; const m = /http:\/\/127\.0\.0\.1:\d+\//.exec(out); if (m) resolve({ url: m[0], out }); });
  });
  check('--scenario 8 builds and serves the scenario', surl.out.includes('scenario 8: Chip C never sees a frame'), surl.out);
  const ss = (await fetch(surl.url + 'events')).body.getReader();
  let sbuf = '';
  const seen = [];
  while (!seen.some((e) => e.type === 'spi')) {
    const { value, done } = await ss.read();
    if (done) break;
    sbuf += decoder.decode(value, { stream: true });
    let n;
    while ((n = sbuf.indexOf('\n\n')) >= 0) { const c = sbuf.slice(0, n); sbuf = sbuf.slice(n + 2); if (c.startsWith('data: ')) seen.push(JSON.parse(c.slice(6))); }
  }
  ss.cancel();
  const sc = seen.find((e) => e.type === 'scenario');
  check('the page gets the scenario title and symptom right after meta, and no fault', seen[0].type === 'meta' && seen[1] === sc && sc.id === 8 &&
        sc.symptom.startsWith('Everything meets its deadlines') && !JSON.stringify(sc).includes('SpiCsIdentifier'), JSON.stringify(sc));
  const sheet = await fetch(surl.url + 'datasheet/');
  check("serves the scenario board's datasheets", sheet.status === 200 && (await sheet.text()).includes('aurix-1'));
  check('page has the scenario banner', pageText.includes('id="scen" hidden') && pageText.includes("case 'scenario'"));
  sb.kill();
}

clearTimeout(timer);
console.log(`RESULT dashboard (${flavor}): ${passed}/${passed + failed} passed`);
process.exit(failed ? 1 : 0);
