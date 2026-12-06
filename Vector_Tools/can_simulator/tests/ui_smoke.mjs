// Opens can_simulator.html?selftest in headless Edge/Chrome and prints the page's own self-test log.
// Usage (from Vector_Tools/can_simulator):  node tests/ui_smoke.mjs     (set BROWSER=... to pick a browser; needs Node 22+)
import { spawn, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const page = pathToFileURL(path.resolve(here, '..', 'can_simulator.html')).href + '?selftest';
const sleep = ms => new Promise(r => setTimeout(r, ms));
const WIN = process.platform === 'win32';
const DEADLINE_MS = 90000, CALL_TIMEOUT_MS = 15000;

if (typeof globalThis.WebSocket !== 'function') { console.error('This script needs Node 22+ (global WebSocket).'); process.exit(2); }
const browser = [process.env.BROWSER,
  'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Google/Chrome/Application/chrome.exe',
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
  '/usr/bin/google-chrome', '/usr/bin/chromium', '/usr/bin/chromium-browser'].filter(Boolean).find(p => fs.existsSync(p));
if (!browser) { console.error('No Edge/Chrome found. Set BROWSER=/path/to/browser.'); process.exit(2); }

const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'cansim-'));
let proc = null, ws = null, browserWs = null, exited = false;

function waitExit(ms) { return new Promise(res => { if (exited) return res(true); const t = setTimeout(() => res(false), ms); proc.once('exit', () => { clearTimeout(t); res(true); }); }); }
// On Windows the launched msedge.exe may hand off to another process and exit, so its pid is not enough:
// find every browser process that was started with our private profile dir.
function profilePids() {
  if (!WIN) return [];
  const ps = `Get-CimInstance Win32_Process | Where-Object { $_.ProcessId -ne $PID -and $_.CommandLine -and $_.CommandLine.Contains('${path.basename(profile)}') } | ForEach-Object { $_.ProcessId }`;
  const r = spawnSync('powershell', ['-NoProfile', '-Command', ps], { encoding: 'utf8' });
  return String(r.stdout || '').split(/\s+/).filter(x => /^\d+$/.test(x));
}
async function cleanup() {
  try { if (ws) ws.close(); } catch { /* ignore */ }
  if (browserWs) {                      // polite shutdown over the browser-level DevTools endpoint
    try { const b = new WebSocket(browserWs); await new Promise((res, rej) => { b.onopen = res; b.onerror = rej; setTimeout(rej, 2000); }); b.send(JSON.stringify({ id: 1, method: 'Browser.close' })); } catch { /* ignore */ }
    for (let i = 0; i < 15 && (WIN ? profilePids().length : !exited); i++) await sleep(200);
  }
  if (WIN) {
    for (const pid of new Set([...(proc && !exited ? [String(proc.pid)] : []), ...profilePids()])) spawnSync('taskkill', ['/PID', pid, '/T', '/F'], { stdio: 'ignore' });
    for (let i = 0; i < 15 && profilePids().length; i++) await sleep(200);
  } else if (proc && !exited) {
    try { process.kill(-proc.pid, 'SIGKILL'); } catch { try { proc.kill('SIGKILL'); } catch { /* ignore */ } }
    await waitExit(3000);
  }
  for (let i = 0; i < 10; i++) {
    try { fs.rmSync(profile, { recursive: true, force: true }); return; } catch { await sleep(300); }
  }
  console.error('warning: could not remove ' + profile);
}
async function die(msg, code = 1) { console.error(msg); await cleanup(); process.exit(code); }
const deadline = setTimeout(() => { die('UI smoke test exceeded ' + DEADLINE_MS / 1000 + ' s; aborted.'); }, DEADLINE_MS);

let log, result;
try {
  // port 0: the browser picks a free port and writes it to <profile>/DevToolsActivePort
  proc = spawn(browser, ['--headless=new', '--disable-gpu', '--no-first-run', '--no-default-browser-check',
    `--user-data-dir=${profile}`, '--remote-debugging-port=0', 'about:blank'], { stdio: 'ignore', detached: !WIN });
  proc.on('error', e => die('could not start the browser: ' + e.message));
  proc.on('exit', () => { exited = true; });

  let port = 0;
  for (let i = 0; i < 100 && !port; i++) {
    await sleep(200);
    try { port = Number(fs.readFileSync(path.join(profile, 'DevToolsActivePort'), 'utf8').split('\n')[0]); } catch { /* not up yet */ }
  }
  if (!port) throw new Error('browser did not report a DevTools port');
  let target = null;
  for (let i = 0; i < 50 && !target; i++) {
    try { target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(t => t.type === 'page'); } catch { /* not up yet */ }
    if (!target) await sleep(200);
  }
  if (!target) throw new Error('browser did not expose a DevTools page');
  try { browserWs = (await (await fetch(`http://127.0.0.1:${port}/json/version`)).json()).webSocketDebuggerUrl; } catch { /* fall back to a hard kill */ }

  ws = new WebSocket(target.webSocketDebuggerUrl);
  let nextId = 0; const waiting = new Map();
  const failAll = why => { for (const w of waiting.values()) w.rej(new Error(why)); waiting.clear(); };
  ws.onmessage = ev => { const m = JSON.parse(ev.data); const w = m.id && waiting.get(m.id); if (w) { waiting.delete(m.id); w.res(m); } };
  ws.onclose = () => failAll('DevTools websocket closed');
  await new Promise((res, rej) => { ws.onopen = res; ws.onerror = () => rej(new Error('DevTools websocket error')); });
  ws.onerror = () => failAll('DevTools websocket error');
  const call = (method, params = {}) => new Promise((res, rej) => {
    const id = ++nextId;
    const t = setTimeout(() => { waiting.delete(id); rej(new Error('CDP call timed out: ' + method)); }, CALL_TIMEOUT_MS);
    waiting.set(id, { res: m => { clearTimeout(t); res(m); }, rej: e => { clearTimeout(t); rej(e); } });
    try { ws.send(JSON.stringify({ id, method, params })); } catch (e) { clearTimeout(t); waiting.delete(id); rej(e); }
  });
  const evalStr = async expression => {
    const r = await call('Runtime.evaluate', { expression, returnByValue: true });
    return (r.result && r.result.result && r.result.result.value) || '';
  };

  await call('Page.navigate', { url: page });
  for (let i = 0; i < 60 && !result; i++) {
    await sleep(250);
    result = await evalStr('document.body && document.body.dataset.selftest || ""');
  }
  log = await evalStr(`document.getElementById('selftest-log')?.textContent`);
} catch (e) {
  console.error('UI smoke test error: ' + e.message);
} finally {
  clearTimeout(deadline);
  await cleanup();
}
console.log(log || '(no self-test log: the page did not finish loading or its script crashed)');
console.log('\nUI self-test: ' + (result || 'no result'));
process.exit(result === 'pass' ? 0 : 1);
