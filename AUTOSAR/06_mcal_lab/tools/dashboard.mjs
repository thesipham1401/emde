#!/usr/bin/env node
// dashboard.mjs - local bridge between the virtual-MCU program and the browser dashboard.
//
//   node tools/dashboard.mjs [--flavor aurix|spc58] [--ref] [--port 8090] [--no-build]
//
// Builds build/<flavor>/app.exe (python tools/build.py app), runs it with --events --pace 1,
// serves tools/dashboard.html on 127.0.0.1 only, relays the program's JSON events to the page
// with Server-Sent Events (GET /events) and the page's commands to the program's stdin (POST /cmd).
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
const flavor = opt('--flavor', 'aurix');
const port = Number(opt('--port', '8090'));
const ref = args.includes('--ref');
const exe = join(ROOT, 'build', flavor, process.platform === 'win32' ? 'app.exe' : 'app');
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');

if (!['aurix', 'spc58'].includes(flavor)) { console.error('--flavor must be aurix or spc58'); process.exit(2); }

if (!args.includes('--no-build')) {
  const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', '--flavor', flavor, ...(ref ? ['--ref'] : [])],
                      { cwd: ROOT, stdio: 'inherit' });
  if (b.status !== 0) { console.error('build failed'); process.exit(1); }
}
if (!existsSync(exe)) { console.error(`missing ${exe}: run without --no-build`); process.exit(1); }

// ---------------------------------------------------------------- program state kept for late-joining pages
const RECENT = 500;
let state;
function resetState() {
  state = { meta: null, clock: null, time: null, regs: new Map(), pins: new Map(), switches: new Map(), recent: [], ended: null };
}

function remember(ev) {
  switch (ev.type) {
    case 'meta': state.meta = ev; break;
    case 'clock': state.clock = ev; break;
    case 'time': state.time = ev; break;
    case 'pin': state.pins.set(ev.pin, ev); break;
    case 'switch': state.switches.set(ev.pin, ev); break;
    case 'end': case 'exit': state.ended = ev; break;
    default: break;
  }
  if (ev.type === 'reg') state.regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (['reg', 'irq', 'gpt', 'det', 'warn', 'switch'].includes(ev.type)) {
    state.recent.push(ev);
    if (state.recent.length > RECENT) state.recent.shift();
  }
}

function snapshot() {
  const out = [];
  if (state.meta) out.push(state.meta);
  if (state.clock) out.push(state.clock);
  out.push(...state.regs.values(), ...state.pins.values(), ...state.switches.values());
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
    let ev;
    try { ev = JSON.parse(line); } catch { ev = { type: 'warn', t: 0, text: `program output: ${line}` }; }
    remember(ev);
    broadcast(ev);
  });
  child.on('exit', (code) => {
    if (me !== child) return;   // an old program killed by restart
    const ev = { type: 'exit', code };
    remember(ev);
    broadcast(ev);
  });
}

function send(cmd) {
  if (child && child.exitCode === null && child.stdin.writable) child.stdin.write(JSON.stringify(cmd) + '\n');
}

function restart() {
  const old = child;
  child = null;
  if (old && old.exitCode === null) { old.stdin.end(); old.kill(); }
  broadcast({ type: 'restart' });
  start();
}

// ---------------------------------------------------------------- HTTP
const page = () => readFileSync(join(ROOT, 'tools', 'dashboard.html'));
const server = http.createServer((req, res) => {
  if (req.method === 'GET' && (req.url === '/' || req.url === '/index.html')) {
    res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
    res.end(page());
  } else if (req.method === 'GET' && req.url === '/events') {
    res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-store', connection: 'keep-alive' });
    for (const ev of snapshot()) res.write(`data: ${JSON.stringify(ev)}\n\n`);
    clients.add(res);
    req.on('close', () => clients.delete(res));
  } else if (req.method === 'POST' && req.url === '/cmd') {
    let body = '';
    req.on('data', (c) => { body += c; if (body.length > 4096) req.destroy(); });
    req.on('end', () => {
      let cmd;
      try { cmd = JSON.parse(body); } catch { res.writeHead(400).end('bad json'); return; }
      if (cmd.cmd === 'restart') restart();
      else if (['switch', 'speed', 'pause', 'resume', 'quit'].includes(cmd.cmd)) send(cmd);
      else { res.writeHead(400).end('unknown command'); return; }
      res.writeHead(204).end();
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
