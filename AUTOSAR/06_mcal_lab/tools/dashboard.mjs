#!/usr/bin/env node
// dashboard.mjs - local bridge between the virtual-MCU program and the browser dashboard.
//
//   node tools/dashboard.mjs [--flavor aurix|spc58] [--variant MCU | --seed N] [--ref] [--port 8090] [--no-build] [--app]
//   node tools/dashboard.mjs --scenario N [--port 8090] [--no-build] [--app]      a planted-fault scenario (M4, tools/scenario.py)
//   node tools/dashboard.mjs --os [--variant MCU] [--ref] [--modes] [--port 8090] [--no-build] [--app]   the app on the OS (integration lab, AURIX)
//     --modes plays step 24's script (tools/modes.py SCRIPT: KL15 and CAN wake-ups at set times, I6) on every (re)start
//
// Builds build/<flavor>/app.exe (python tools/build.py app), runs it with --events --pace 1,
// serves tools/dashboard.html on 127.0.0.1 only, relays the program's JSON events to the page
// with Server-Sent Events (GET /events) and the page's commands to the program's stdin (POST /cmd).
// GET /datasheet/ serves the datasheets of the variant set that the build wrote to build/<flavor>/datasheet/ (AURIX only:
// SPC58 has no SPI board, so no datasheets). GET /spi_view.mjs serves the SPI tab's logic (M3d), GET /timeline_view.mjs the Timeline
// tab's (integration lab I1: with --os the program is build/aurix/os_app.exe, `build.py app --os`). --app opens the page in an Edge or
// Chrome app window, or the default browser when neither is there.
// Node 22, no npm packages.
import http from 'node:http';
import { spawn, spawnSync } from 'node:child_process';
import { readFileSync, existsSync, statSync, readdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createInterface } from 'node:readline';
import { resetState, remember, snapshot } from './dashboard_state.mjs';
import { browserCandidates } from './spi_view.mjs';

const ROOT = dirname(dirname(fileURLToPath(import.meta.url)));
const args = process.argv.slice(2);
const opt = (name, dflt) => { const i = args.indexOf(name); return i >= 0 && i + 1 < args.length ? args[i + 1] : dflt; };
const variant = opt('--variant', null);
const scenarioArg = opt('--scenario', null);
if (scenarioArg !== null && (!/^\d{1,2}$/.test(scenarioArg) || ['--variant', '--seed', '--ref', '--flavor'].some((o) => args.includes(o)))) {
  console.error('--scenario takes a scenario number and no --variant, --seed, --ref or --flavor (the scenario fixes them)'); process.exit(2);
}
const seed = opt('--seed', null);
// a variant set names its MCU variant (aurix-1, aurix-2, seed:N:aurix), and that fixes the flavour
// a variant set is one MCU variant name: the flavour is the part before the dash, or the last field of seed:N:<flavour>
if (variant && variant.includes(',')) {
  console.error('a variant set is now one MCU variant name (for example aurix-1 or seed:7:aurix); the SBC and EEPROM are retired'); process.exit(2);
}
const variantFlavor = !variant ? null
  : variant.startsWith('seed:') ? (variant.split(':')[2] || '').trim() : variant.trim().split('-')[0];
if (variant && seed !== null) { console.error('give --variant or --seed, not both'); process.exit(2); }
const flavorArg = opt('--flavor', null);
if (variantFlavor && flavorArg && flavorArg !== variantFlavor) {
  console.error(`--flavor ${flavorArg} disagrees with the flavour of --variant (${variantFlavor}): leave --flavor out`); process.exit(2);
}
const flavor = scenarioArg !== null ? 'aurix' : flavorArg || variantFlavor || 'aurix';
const osApp = args.includes('--os');
if (osApp && (scenarioArg !== null || seed !== null || flavor !== 'aurix')) {
  console.error('--os is the AURIX app on the OS: it takes --variant (an AURIX board), --ref, --port, --no-build and --app only'); process.exit(2);
}
const modesRun = args.includes('--modes');
if (modesRun && !osApp) { console.error('--modes is step 24\'s script for the app on the OS: give --os too'); process.exit(2); }
const port = Number(opt('--port', '8090'));
const ref = args.includes('--ref');
const scenDir = scenarioArg === null ? null : join(ROOT, 'build', 'scenario', String(Number(scenarioArg)).padStart(2, '0'));
const exe = join(scenDir || join(ROOT, 'build', flavor), (osApp ? 'os_app' : 'app') + (process.platform === 'win32' ? '.exe' : ''));
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');

if (!['aurix', 'spc58'].includes(flavor)) { console.error('--flavor must be aurix or spc58'); process.exit(2); }

if (scenarioArg !== null && !args.includes('--no-build')) {
  const b = spawnSync(python, [join(ROOT, 'tools', 'scenario.py'), scenarioArg, '--build-only'], { cwd: ROOT, stdio: 'inherit' });
  if (b.status !== 0) { console.error('scenario build failed'); process.exit(1); }
} else if (!args.includes('--no-build')) {
  const set = variant ? ['--variant', variant] : seed ? ['--seed', seed, '--flavor', flavor] : ['--flavor', flavor];
  const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', ...set, ...(ref ? ['--ref'] : []), ...(osApp ? ['--os'] : [])],
                      { cwd: ROOT, stdio: 'inherit' });
  if (b.status !== 0) { console.error('build failed'); process.exit(1); }
}
if (!existsSync(exe)) { console.error(`missing ${exe}: run without --no-build`); process.exit(1); }

// the scenario's title and symptom for the page header (never its faults)
let scenarioInfo = null;
if (scenarioArg !== null) {
  const file = readdirSync(join(ROOT, 'scenarios')).find((f) => f.startsWith(String(Number(scenarioArg)).padStart(2, '0') + '_'));
  if (!file) { console.error(`no scenario ${scenarioArg}`); process.exit(2); }
  const s = JSON.parse(readFileSync(join(ROOT, 'scenarios', file), 'utf-8'));
  scenarioInfo = { type: 'scenario', id: s.id, title: s.title, symptom: s.symptom, variant: s.variant, modes: !!s.modes };
}

// I6: step 24's script (tools/modes.py SCRIPT), for --modes and the scenarios that play it
let scriptArgs = [];
if (modesRun || (scenarioInfo && scenarioInfo.modes)) {
  const r = spawnSync(python, ['-c', 'import json, sys; sys.path.insert(0, "tools"); import modes; print(json.dumps(modes.script_args()))'],
                      { cwd: ROOT, encoding: 'utf-8' });
  if (r.status !== 0) { console.error('cannot read tools/modes.py SCRIPT'); process.exit(1); }
  scriptArgs = JSON.parse(r.stdout);
}

// ---------------------------------------------------------------- the program
const clients = new Set();
let child = null;

function broadcast(ev) {
  const data = `data: ${JSON.stringify(ev)}\n\n`;
  for (const res of clients) res.write(data);
}

function start() {
  resetState();
  if (scenarioInfo) remember(scenarioInfo);
  child = spawn(exe, ['--events', '--pace', '1', ...scriptArgs], { cwd: ROOT, stdio: ['pipe', 'pipe', 'inherit'] });
  const me = child;
  createInterface({ input: child.stdout }).on('line', (line) => {
    if (me !== child) return;   // buffered output of a program killed by restart
    let ev;
    try { ev = JSON.parse(line); } catch { ev = { type: 'warn', t: 0, text: `program output: ${line}` }; }
    remember(ev);
    broadcast(ev);
  });
  child.stdin.on('error', () => {});   // EPIPE when the program has just died
  child.on('error', (err) => {         // spawn failure
    if (me !== child) return;
    console.error(`cannot run ${exe}: ${err.message}`);
    for (const ev of [{ type: 'warn', t: 0, text: `cannot run the program: ${err.message}` }, { type: 'exit', code: -1 }]) {
      remember(ev);
      broadcast(ev);
    }
  });
  child.on('exit', (code) => {
    if (me !== child) return;   // an old program killed by restart
    const ev = { type: 'exit', code };
    remember(ev);
    broadcast(ev);
  });
}

function send(cmd) {
  if (child && child.exitCode === null && child.stdin.writable) {
    try { child.stdin.write(JSON.stringify(cmd) + '\n'); } catch { /* program is gone */ }
  }
}

function restart() {
  const old = child;
  child = null;
  if (old && old.exitCode === null) { try { old.stdin.end(); } catch { /* already closed */ } old.kill(); }
  broadcast({ type: 'restart' });
  start();
}

// ---------------------------------------------------------------- commands from the page
// rebuilds the command from known fields only; null when it is not acceptable
function cleanCommand(c) {
  if (c === null || typeof c !== 'object' || Array.isArray(c)) return null;
  const known = (...keys) => Object.keys(c).every((k) => k === 'cmd' || keys.includes(k));
  switch (c.cmd) {
    case 'switch':
      if (!known('pin', 'closed') || typeof c.pin !== 'string' || !/^[A-Za-z0-9_.]{1,15}$/.test(c.pin) || typeof c.closed !== 'boolean') return null;
      return { cmd: 'switch', pin: c.pin, closed: c.closed };
    case 'sensor':
      if (!known('name', 'value') || typeof c.name !== 'string' || !/^[A-Za-z0-9_]{1,31}$/.test(c.name) ||
          !Number.isInteger(c.value) || Math.abs(c.value) > 1e7) return null;
      return { cmd: 'sensor', name: c.name, value: c.value };
    case 'speed':
      if (!known('x') || typeof c.x !== 'number' || !Number.isFinite(c.x) || c.x <= 0) return null;
      return { cmd: 'speed', x: c.x };
    case 'wup':   // no fields: a valid pattern now; dom1, rec, dom2 (ns): a test pattern, all three or none
      if (!known('dom1', 'rec', 'dom2')) return null;
      if (c.dom1 === undefined && c.rec === undefined && c.dom2 === undefined) return { cmd: 'wup' };
      if (![c.dom1, c.rec, c.dom2].every((v) => Number.isInteger(v) && v >= 1 && v <= 1e8)) return null;
      return { cmd: 'wup', dom1: c.dom1, rec: c.rec, dom2: c.dom2 };
    case 'pause': case 'resume': case 'quit': case 'restart':
      return known() ? { cmd: c.cmd } : null;
    default:
      return null;
  }
}

// ---------------------------------------------------------------- HTTP
const page = () => readFileSync(join(ROOT, 'tools', 'dashboard.html'));
const SHEETS = scenDir ? join(scenDir, 'datasheet') : join(ROOT, 'build', flavor, 'datasheet');
// /datasheet/ and /datasheet/<page>.html: only plain page names, so no path can leave the folder
function datasheet(req, res) {
  if (flavor !== 'aurix') {
    res.writeHead(404, { 'content-type': 'text/plain; charset=utf-8' }).end('SPC58 has no SPI board, so it has no datasheets');
    return;
  }
  if (req.url === '/datasheet') { res.writeHead(301, { location: '/datasheet/' }).end(); return; }
  const m = /^\/datasheet\/([a-z0-9]+\.html)?$/.exec(req.url);
  const file = m && join(SHEETS, m[1] || 'index.html');
  if (!file || !existsSync(file)) {
    res.writeHead(404, { 'content-type': 'text/plain; charset=utf-8' }).end('no such datasheet page (build the app without --no-build to write them)');
    return;
  }
  res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
  res.end(readFileSync(file));
}
const server = http.createServer((req, res) => {
  if (req.method === 'GET' && (req.url === '/' || req.url === '/index.html')) {
    res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
    res.end(page());
  } else if (req.method === 'GET' && (req.url === '/spi_view.mjs' || req.url === '/timeline_view.mjs')) {
    res.writeHead(200, { 'content-type': 'text/javascript; charset=utf-8', 'cache-control': 'no-store' });
    res.end(readFileSync(join(ROOT, 'tools', req.url.slice(1))));
  } else if (req.method === 'GET' && req.url.startsWith('/datasheet')) {
    datasheet(req, res);
  } else if (req.method === 'GET' && req.url === '/events') {
    res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-store', connection: 'keep-alive' });
    for (const ev of snapshot()) res.write(`data: ${JSON.stringify(ev)}\n\n`);
    clients.add(res);
    req.on('close', () => clients.delete(res));
  } else if (req.method === 'POST' && req.url === '/cmd') {
    let body = '';
    req.on('data', (c) => { body += c; if (body.length > 4096) req.destroy(); });
    const origin = req.headers.origin;
    if (origin !== undefined && origin !== `http://127.0.0.1:${server.address().port}`) {
      res.writeHead(403).end('foreign origin');
      req.resume();
      return;
    }
    req.on('end', () => {
      try {
        let parsed;
        try { parsed = JSON.parse(body); } catch { res.writeHead(400).end('bad json'); return; }
        const cmd = cleanCommand(parsed);
        if (cmd === null) { res.writeHead(400).end('bad command'); return; }
        if (cmd.cmd === 'restart') restart(); else send(cmd);
        res.writeHead(204).end();
      } catch (err) {
        console.error(`/cmd failed: ${err.message}`);
        if (!res.headersSent) res.writeHead(400).end('bad request');
      }
    });
  } else {
    res.writeHead(404).end();
  }
});

start();
server.listen(port, '127.0.0.1', () => {
  const url = `http://127.0.0.1:${server.address().port}/`;
  console.log(`MCAL lab dashboard (${scenarioInfo ? `scenario ${scenarioInfo.id}: ${scenarioInfo.title}` : flavor + (osApp ? ', app on the OS' : '') + (ref ? ', reference drivers' : '')}): ${url}`);
  if (args.includes('--app')) openWindow(url);
});

// --app: the first candidate that starts; a launcher that exits non-zero (cmd start, open -na) moves on to the next
function openWindow(url) {
  const isFile = (p) => { try { return statSync(p).isFile(); } catch { return false; } };
  const list = browserCandidates(process.platform, process.env, isFile, url);
  const tryAt = (i) => {
    if (i >= list.length) { console.log(`could not open a browser: open ${url} yourself`); return; }
    const c = list[i];
    let done = false;
    const next = () => { if (!done) { done = true; tryAt(i + 1); } };
    try {
      const p = spawn(c.cmd, c.args, { detached: true, stdio: 'ignore', windowsHide: true });
      p.on('error', next);
      p.on('exit', (code) => { if (code) next(); else done = true; });   // a browser that stays open never exits here: fine
      p.unref();
    } catch { next(); }
  };
  tryAt(0);
}

function shutdown() {
  if (child && child.exitCode === null) child.kill();
  for (const res of clients) res.end();
  server.close();
  process.exit(0);
}
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
