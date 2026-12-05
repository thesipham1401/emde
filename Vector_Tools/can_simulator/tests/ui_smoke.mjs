// Opens can_simulator.html?selftest in headless Edge/Chrome and prints the page's own self-test log.
// Usage (from Vector_Tools/can_simulator):  node tests/ui_smoke.mjs     (set BROWSER=... to pick a browser)
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const page = pathToFileURL(path.resolve(here, '..', 'can_simulator.html')).href + '?selftest';
const browser = [process.env.BROWSER,
  'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Google/Chrome/Application/chrome.exe',
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
  '/usr/bin/google-chrome', '/usr/bin/chromium', '/usr/bin/chromium-browser'].filter(Boolean).find(p => fs.existsSync(p));
if (!browser) { console.error('No Edge/Chrome found. Set BROWSER=/path/to/browser.'); process.exit(2); }

const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'cansim-'));
let dom = '';
// Windows Edge is a GUI-subsystem exe: --dump-dom prints nothing to a pipe. Drive it over the DevTools protocol instead.
const port = 9300 + Math.floor(Math.random() * 500);
const proc = spawn(browser, ['--headless=new', '--disable-gpu', '--no-first-run', '--no-default-browser-check',
  `--user-data-dir=${profile}`, `--remote-debugging-port=${port}`, 'about:blank'], { stdio: 'ignore' });
const sleep = ms => new Promise(r => setTimeout(r, ms));
try {
  let target = null;
  for (let i = 0; i < 100 && !target; i++) {
    await sleep(200);
    try { target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(t => t.type === 'page'); } catch { /* not up yet */ }
  }
  if (!target) throw new Error('browser did not expose a DevTools page');
  const ws = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
  let nextId = 0; const waiting = new Map();
  ws.onmessage = ev => { const m = JSON.parse(ev.data); if (m.id && waiting.has(m.id)) { waiting.get(m.id)(m); waiting.delete(m.id); } };
  const call = (method, params = {}) => new Promise(res => { const id = ++nextId; waiting.set(id, res); ws.send(JSON.stringify({ id, method, params })); });
  await call('Page.navigate', { url: page });
  for (let i = 0; i < 60; i++) {
    await sleep(250);
    const r = await call('Runtime.evaluate', { expression: 'document.body && document.body.dataset.selftest || ""' });
    if (r.result && r.result.result && r.result.result.value) break;
  }
  const r = await call('Runtime.evaluate', { expression: 'document.documentElement.outerHTML' });
  dom = (r.result && r.result.result && r.result.result.value) || '';
  ws.close();
} finally {
  proc.kill();
  await sleep(500);
  try { fs.rmSync(profile, { recursive: true, force: true }); } catch { /* browser may still hold files */ }
}
const unescape = s => s.replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&quot;/g, '"').replace(/&amp;/g, '&');
const log = (dom.match(/<pre id="selftest-log">([\s\S]*?)<\/pre>/) || [])[1];
const result = (dom.match(/data-selftest="(\w+)"/) || [])[1];
console.log(log ? unescape(log) : '(no self-test log: the page did not finish loading or its script crashed)');
console.log('\nUI self-test: ' + (result || 'no result'));
process.exit(result === 'pass' ? 0 : 1);
