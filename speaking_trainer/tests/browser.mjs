// Starts the real page in headless Edge. Voice, microphone, recogniser, camera and the online services are replaced by fakes.
// Used by ui_smoke.mjs and tools/walk.mjs.
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { createApp } from '../server.mjs';
import { fakeGithub } from './fake_github.js';
import { fakeGoogle } from './fake_google.js';
import { fakeAzure } from './fake_azure.js';
import { encodeWav } from '../app/assess.js';

const browser = [process.env.BROWSER, 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', 'C:/Program Files/Microsoft/Edge/Application/msedge.exe', 'C:/Program Files/Google/Chrome/Application/chrome.exe'].filter(Boolean).find(p => fs.existsSync(p));
export const sleep = ms => new Promise(r => setTimeout(r, ms));

// __noCam: the camera's error name. __slowCam: ms until it starts.
// __say: what the recogniser will hear. __fail: 'mic' or 'network'. __spoken: what the model voice said.
const SOUND = Buffer.from(encodeWav(new Float32Array(3200))).toString('base64');
const FAKES = `(() => {
  if (!navigator.mediaDevices) return;      // about:blank
  window.__spoken = []; window.__say = ''; window.__fail = '';
  const voices = [{ name: 'Microsoft Ava Online (Natural) - English (United States)', lang: 'en-US', voiceURI: 'ava' }, { name: 'Microsoft Andrew Online (Natural) - English (United States)', lang: 'en-US', voiceURI: 'andrew' }];
  Object.defineProperty(window, 'SpeechSynthesisUtterance', { value: class { constructor(t) { this.text = t; } } });
  Object.defineProperty(window, 'speechSynthesis', { value: { getVoices: () => voices, addEventListener() {}, cancel() {}, speak(u) { __spoken.push([u.voice?.voiceURI, u.text, u.rate]); setTimeout(() => { u.onstart?.(); if (window.__speakMs) { u.onboundary?.({ name: 'word', charIndex: 0 }); setTimeout(() => u.onend?.(), __speakMs); } else u.onend?.(); }, 5); } } });
  navigator.mediaDevices.getUserMedia = async want => {
    if (want.video) {           // a real video stream, drawn on a canvas. __asked: what was requested; __cams: every camera track handed out
      (window.__asked ??= []).push(want); if (window.__noCam) throw new DOMException('no', __noCam); await new Promise(r => setTimeout(r, window.__slowCam ?? 0));
      const c = document.createElement('canvas'); c.width = 640; c.height = 480; const g = c.getContext('2d'), draw = () => { g.fillStyle = '#789'; g.fillRect(0, 0, 640, 480); g.fillStyle = '#c66'; g.fillRect(80, 200, 160, 80); requestAnimationFrame(draw); }; draw();
      const s = c.captureStream(15); (window.__cams ??= []).push(...s.getTracks()); return s;
    }
    window.__mics = (window.__mics ?? 0) + 1;
    if (__fail === 'mic') throw new DOMException('no', 'NotAllowedError'); return { getTracks: () => [{ stop() {} }] }; };
  window.__RealRecorder = window.MediaRecorder; window.__RealAudio = window.AudioContext;
  const wav = Uint8Array.from(atob('${SOUND}'), c => c.charCodeAt(0));
  window.MediaRecorder = class { mimeType = 'audio/wav'; start() {} stop() { this.ondataavailable({ data: new Blob([window.__broken ? 'x' : wav]) }); this.onstop(); } };
  window.AudioContext = undefined;
  const R = class { start() { window.__continuous = this.continuous; setTimeout(() => { if (__fail === 'network' || __fail === 'not-allowed') { this.onerror?.({ error: __fail }); this.onend?.(); } else if (__say) this.onresult?.({ results: [[{ transcript: '' }], __say.split('|').map(transcript => ({ transcript }))] }); if (window.__endsItself) this.onend?.(); }, 10); } stop() { setTimeout(() => this.onend?.(), 5); } };
  window.SpeechRecognition = window.webkitSpeechRecognition = R;
  window.confirm = () => true;
  // GitHub, with its gists kept in sessionStorage so that they outlive a reload
  ${fakeGithub}
  const gh = window.__gh = fakeGithub(JSON.parse(sessionStorage.getItem('gists') ?? '{}')); gh.changed = () => sessionStorage.setItem('gists', JSON.stringify(gh.gists));
  ${fakeAzure}
  const az = window.__az = fakeAzure();
  // Google sign-in and Drive, with the files kept in sessionStorage too
  ${fakeGoogle}
  const gg = window.__gg = fakeGoogle(JSON.parse(sessionStorage.getItem('drive') ?? '{}')); gg.changed = () => sessionStorage.setItem('drive', JSON.stringify(gg.files));
  window.google = gg.google; window.__googleClientId = 'test.apps.googleusercontent.com';
  const realFetch = window.fetch; window.fetch = (url, o) => String(url).startsWith('https://www.googleapis.com') ? gg.fetch(url, o) : String(url).startsWith('https://api.github.com') ? gh.fetch(url, o) : String(url).includes('.stt.speech.microsoft.com') ? az.fetch(url, o) : realFetch(url, o);
})()`;

// site: a published copy instead of these files. shots: folder for screenshots (none without it). extra: more script to run before the page's own.
export async function openBrowser({ site, shots, width = 1280, height = 900, extra = '' } = {}) {
  if (!browser) throw new Error('No Edge/Chrome found. Set BROWSER=/path/to/browser.');
  const server = createApp(); await new Promise(r => server.listen(0, '127.0.0.1', r));
  const url = site ?? `http://127.0.0.1:${server.address().port}/`, profile = fs.mkdtempSync(path.join(os.tmpdir(), 'speaking-'));
  const proc = spawn(browser, ['--headless=new', '--disable-gpu', '--autoplay-policy=no-user-gesture-required', '--no-first-run', '--no-default-browser-check', '--window-size=1280,900', `--user-data-dir=${profile}`, '--remote-debugging-port=0', 'about:blank'], { stdio: 'ignore' });
  let version;
  async function close() {
    server.close(); server.closeAllConnections();
    try { const b = new WebSocket(version.webSocketDebuggerUrl); await new Promise((r, j) => { b.onopen = r; b.onerror = j; }); b.send('{"id":1,"method":"Browser.close"}'); await sleep(1200); } catch { proc.kill(); }
    for (let i = 0; i < 12; i++) { try { fs.rmSync(profile, { recursive: true, force: true }); break; } catch { await sleep(300); } }
  }
  try {
    let port; for (let i = 0; i < 100 && !port; i++) { await sleep(150); try { port = Number(fs.readFileSync(path.join(profile, 'DevToolsActivePort'), 'utf8').split('\n')[0]); } catch { /* not up yet */ } }
    version = await (await fetch(`http://127.0.0.1:${port}/json/version`)).json();
    const target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(t => t.type === 'page');
    const ws = new WebSocket(target.webSocketDebuggerUrl); await new Promise((r, j) => { ws.onopen = r; ws.onerror = j; });
    const wait = new Map(), problems = []; let id = 0;
    ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id) { wait.get(m.id)?.(m); wait.delete(m.id); } else if (m.method === 'Runtime.exceptionThrown') problems.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text); else if (m.method === 'Log.entryAdded' && m.params.entry.level === 'error') problems.push(m.params.entry.text); };
    const call = (method, params = {}) => new Promise(r => { wait.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
    const js = async expression => { const r = (await call('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true })).result; if (r.exceptionDetails) throw new Error(expression + ': ' + (r.exceptionDetails.exception?.description ?? r.exceptionDetails.text)); return r.result.value; };
    const text = sel => js(`document.querySelector(${JSON.stringify(sel)})?.innerText ?? ''`);
    const click = sel => js(`document.querySelector(${JSON.stringify(sel)}).click()`);
    const key = k => js(`document.body.dispatchEvent(new KeyboardEvent('keydown', { key: ${JSON.stringify(k)}, bubbles: true }))`);
    const until = async (expr, what) => { for (let i = 0; i < 100; i++) { if (await js(expr)) return; await sleep(30); } throw new Error('never happened: ' + what + '\n' + await text('#main')); };
    const size = (w, hgt) => call('Emulation.setDeviceMetricsOverride', { width: w, height: hgt, deviceScaleFactor: 1, mobile: false });
    const scheme = value => call('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value }] });
    const shot = async name => { if (!shots) return; fs.mkdirSync(shots, { recursive: true }); const r = await call('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(path.join(shots, name + '.png'), Buffer.from(r.result.data, 'base64')); };
    const tab = name => js(`[...document.querySelectorAll('.tab')].find(b => b.innerText === ${JSON.stringify(name)}).click()`);
    const lesson = n => js(`(() => { for (const l of document.querySelectorAll('.levels button')) { document.getElementById(l.id).click(); const b = [...document.querySelectorAll('ol.lessons button')].find(x => x.querySelector('.num').innerText === '${n}'); if (b) return b.click(); } throw new Error('no lesson ${n}'); })()`);
    await call('Page.enable'); await call('Runtime.enable'); await call('Log.enable');
    await call('Page.addScriptToEvaluateOnNewDocument', { source: FAKES + ';\n' + extra });
    await size(width, height); await scheme('light');
    return { url, problems, call, js, text, click, key, until, size, scheme, shot, tab, lesson, close };
  } catch (e) { await close(); throw e; }
}
