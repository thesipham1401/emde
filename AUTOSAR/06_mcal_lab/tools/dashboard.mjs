#!/usr/bin/env node
// dashboard.mjs - local bridge between the virtual-MCU program and the browser dashboard.
//
//   node tools/dashboard.mjs [--flavor aurix|spc58] [--variant MCU | --seed N] [--ref] [--port 8090] [--no-build]
//
// Builds build/<flavor>/app.exe (python tools/build.py app), runs it with --events --pace 1,
// serves tools/dashboard.html on 127.0.0.1 only, relays the program's JSON events to the page
// with Server-Sent Events (GET /events) and the page's commands to the program's stdin (POST /cmd).
// GET /datasheet/ serves the datasheets of the variant set that the build wrote to build/<flavor>/datasheet/ (AURIX only:
// SPC58 has no SPI board, so no datasheets).
// Node 22, no npm packages.
import http from 'node:http';
import { spawn, spawnSync } from 'node:child_process';
import { readFileSync, existsSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createInterface } from 'node:readline';

const ROOT = dirname(dirname(fileURLToPath(import.meta.url)));
const args = process.argv.slice(2);
const opt = (name, dflt) => { const i = args.indexOf(name); return i >= 0 && i + 1 < args.length ? args[i + 1] : dflt; };
const variant = opt('--variant', null);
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
const flavor = flavorArg || variantFlavor || 'aurix';
const port = Number(opt('--port', '8090'));
const ref = args.includes('--ref');
const exe = join(ROOT, 'build', flavor, process.platform === 'win32' ? 'app.exe' : 'app');
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');

if (!['aurix', 'spc58'].includes(flavor)) { console.error('--flavor must be aurix or spc58'); process.exit(2); }

if (!args.includes('--no-build')) {
  const set = variant ? ['--variant', variant] : seed ? ['--seed', seed, '--flavor', flavor] : ['--flavor', flavor];
  const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', ...set, ...(ref ? ['--ref'] : [])],
                      { cwd: ROOT, stdio: 'inherit' });
  if (b.status !== 0) { console.error('build failed'); process.exit(1); }
}
if (!existsSync(exe)) { console.error(`missing ${exe}: run without --no-build`); process.exit(1); }

// ---------------------------------------------------------------- program state kept for late-joining pages
const RECENT = 500;
let state;
function resetState() {
  state = { meta: null, chips: null, clock: null, time: null, regs: new Map(), pins: new Map(), switches: new Map(),
            chipState: new Map(), sensors: new Map(), recent: [], ended: null };
}

function remember(ev) {
  switch (ev.type) {
    case 'meta': state.meta = ev; break;
    case 'chips': state.chips = ev; break;
    case 'chip': state.chipState.set(ev.idx, ev); break;
    case 'sensor': state.sensors.set(ev.name, ev); break;
    case 'clock': state.clock = ev; break;
    case 'time': state.time = ev; break;
    case 'pin': state.pins.set(ev.pin, ev); break;
    case 'switch': state.switches.set(ev.pin, ev); break;
    case 'end': case 'exit': state.ended = ev; break;
    default: break;
  }
  if (ev.type === 'reg') state.regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (['reg', 'irq', 'gpt', 'det', 'warn', 'switch', 'chip', 'sensor'].includes(ev.type)) {
    state.recent.push(ev);
    if (state.recent.length > RECENT) state.recent.shift();
  }
}

function snapshot() {
  const out = [];
  if (state.meta) out.push(state.meta);
  if (state.chips) out.push(state.chips);
  if (state.clock) out.push(state.clock);
  // reg/switch/chip/sensor snapshot items only restore the page state; the history item fills the log
  for (const ev of [...state.regs.values(), ...state.switches.values(), ...state.chipState.values(), ...state.sensors.values()]) {
    out.push({ ...ev, snap: true });
  }
  out.push(...state.pins.values());
  out.push({ type: 'history', events: state.recent });
  if (state.time) out.push(state.time);
  if (state.ended) out.push(state.ended);
  return out;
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
  child = spawn(exe, ['--events', '--pace', '1'], { cwd: ROOT, stdio: ['pipe', 'pipe', 'inherit'] });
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
    case 'pause': case 'resume': case 'quit': case 'restart':
      return known() ? { cmd: c.cmd } : null;
    default:
      return null;
  }
}

// ---------------------------------------------------------------- HTTP
const page = () => readFileSync(join(ROOT, 'tools', 'dashboard.html'));
const SHEETS = join(ROOT, 'build', flavor, 'datasheet');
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
  console.log(`MCAL lab dashboard (${flavor}${ref ? ', reference drivers' : ''}): http://127.0.0.1:${server.address().port}/`);
});

function shutdown() {
  if (child && child.exitCode === null) child.kill();
  for (const res of clients) res.end();
  server.close();
  process.exit(0);
}
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
