#!/usr/bin/env node
// test_dashboard.mjs - smoke test of tools/dashboard.mjs with the reference drivers.
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, an unknown command and a restart.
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
check('serves the page', page.status === 200 && (await page.text()).includes('MCAL lab dashboard'));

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
const gpt = await waitFor((e) => e.type === 'gpt');
check('relays Gpt notifications (paced at x1)', gpt && gpt.t >= 10e6);

const sw = meta.board.find((x) => x.kind === 'switch');
const r1 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'switch', pin: sw.pin, closed: true }) });
const swEv = await waitFor((e) => e.type === 'switch');
check('switch command reaches the program', r1.status === 204 && swEv && swEv.pin === sw.pin && swEv.closed === true);

const r2 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'format-disk' }) });
check('unknown command is refused', r2.status === 400);

await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'restart' }) });
const again = await waitFor((e) => e.type === 'restart');
const meta2 = again && await waitFor((e) => e.type === 'meta');
check('restart runs the program again', !!meta2);

clearTimeout(timer);
stream.cancel();
bridge.kill();
console.log(`RESULT dashboard (${flavor}): ${passed}/${passed + failed} passed`);
process.exit(failed ? 1 : 0);
