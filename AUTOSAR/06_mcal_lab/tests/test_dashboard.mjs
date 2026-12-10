#!/usr/bin/env node
// test_dashboard.mjs - smoke test of tools/dashboard.mjs with the reference drivers.
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, the chips panel data and the sensor command (aurix-1), an unknown command,
// the datasheet pages and a restart.
import { spawn, spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = dirname(dirname(fileURLToPath(import.meta.url)));
const i = process.argv.indexOf('--flavor');
const flavor = i > 0 ? process.argv[i + 1] : 'aurix';
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');
let failed = 0, passed = 0;
const check = (name, ok, detail = '') => {
  if (ok) { passed++; console.log(`PASS  dashboard ${name}`); } else { failed++; console.log(`FAIL  dashboard ${name} ${detail}`); }
};

const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', '--flavor', flavor, '--ref'], { cwd: ROOT, encoding: 'utf-8' });
if (b.status !== 0) { console.log(b.stdout, b.stderr); process.exit(1); }

const bridge = spawn(process.execPath, [join(ROOT, 'tools', 'dashboard.mjs'), '--flavor', flavor, '--port', '0', '--no-build'],
                     { cwd: ROOT, stdio: ['ignore', 'pipe', 'inherit'] });
const timer = setTimeout(() => { console.log('FAIL  dashboard timed out'); bridge.kill(); process.exit(1); }, 20000);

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
  check('sends each chip waiting in WAKE with RST low', states.length === 3 &&
        states.every((s) => s.mode === 'WAKE' && s.rst === 0 && s.sync === 0 && s.int === 1), JSON.stringify(states));
  check('sends the TCAN2451 in Standby with nINT low and nRST high', tcan && tcan.mode === 'Standby' && tcan.nint === 0 && tcan.nrst === 1, JSON.stringify(tcan));
  const temp = early.find((e) => e.type === 'sensor' && e.name === 'CoolantTemp');
  check('sends each sensor value at the start', temp && temp.value === 25);
  const r = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'sensor', name: 'CoolantTemp', value: 85 }) });
  const set = await waitFor((e) => e.type === 'sensor' && e.name === 'CoolantTemp');
  check('sensor command changes the sensor', r.status === 204 && set && set.value === 85);
  await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'sensor', name: 'CoolantTemp', value: 200 }) });
  const w = await waitFor((e) => e.type === 'warn' && e.text.startsWith('sensor CoolantTemp'));
  check('a value outside the range is refused with a warning', w && w.text === 'sensor CoolantTemp: 200 is outside -40..150', w && w.text);
} else {
  check('a lab board sends no chips', chips === undefined);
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
  while (!types.includes('history')) {
    const { value, done } = await late.read();
    if (done) break;
    lb += decoder.decode(value, { stream: true });
    let n;
    while ((n = lb.indexOf('\n\n')) >= 0) { const c = lb.slice(0, n); lb = lb.slice(n + 2); if (c.startsWith('data: ')) types.push(JSON.parse(c.slice(6)).type); }
  }
  late.cancel();
  check('late-joining page gets meta first and a history', types[0] === 'meta' && types.includes('history'), types.join(','));
  if (flavor === 'aurix') check('late-joining page gets the chips right after meta', types[1] === 'chips', types.join(','));
}

await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'restart' }) });
const again = await waitFor((e) => e.type === 'restart');
const meta2 = again && await waitFor((e) => e.type === 'meta');
check('restart runs the program again', !!meta2);

clearTimeout(timer);
stream.cancel();
bridge.kill();
console.log(`RESULT dashboard (${flavor}): ${passed}/${passed + failed} passed`);
process.exit(failed ? 1 : 0);
