// Drives the real page in headless Edge through a whole session. Voice, microphone and recogniser are replaced by fakes.
// Usage (from speaking_trainer):  node tests/ui_smoke.mjs [folder for screenshots]
// SITE=https://... tests a published copy instead of these files.
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { createApp } from '../server.mjs';
import { LESSONS, PACKS } from '../app/lessons.js';
import { VI } from '../app/vi.js';
import { CALLS } from '../app/dental-calls.js';
import { fakeGithub } from './fake_github.js';
import { fakeGoogle } from './fake_google.js';
import { fakeAzure } from './fake_azure.js';
import { encodeWav } from '../app/assess.js';

const browser = [process.env.BROWSER, 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', 'C:/Program Files/Microsoft/Edge/Application/msedge.exe', 'C:/Program Files/Google/Chrome/Application/chrome.exe'].filter(Boolean).find(p => fs.existsSync(p));
if (!browser) { console.error('No Edge/Chrome found. Set BROWSER=/path/to/browser.'); process.exit(2); }
const shots = process.argv[2], sleep = ms => new Promise(r => setTimeout(r, ms));
const server = createApp(); await new Promise(r => server.listen(0, '127.0.0.1', r));
const URL_ = process.env.SITE ?? `http://127.0.0.1:${server.address().port}/`, profile = fs.mkdtempSync(path.join(os.tmpdir(), 'speaking-'));
const proc = spawn(browser, ['--headless=new', '--disable-gpu', '--autoplay-policy=no-user-gesture-required', '--no-first-run', '--no-default-browser-check', '--window-size=1280,900', `--user-data-dir=${profile}`, '--remote-debugging-port=0', 'about:blank'], { stdio: 'ignore' });
let failed = 0, version;
const check = (name, ok, info) => { console.log((ok ? 'ok   ' : 'FAIL ') + name + (ok ? '' : '  ' + JSON.stringify(info))); if (!ok) failed++; };
const deadline = setTimeout(() => { console.error('timed out'); finish(1); }, 180000);
async function finish(code) {
  clearTimeout(deadline); server.close(); server.closeAllConnections();
  try { const b = new WebSocket(version.webSocketDebuggerUrl); await new Promise((r, j) => { b.onopen = r; b.onerror = j; }); b.send('{"id":1,"method":"Browser.close"}'); await sleep(1200); } catch { proc.kill(); }
  for (let i = 0; i < 12; i++) { try { fs.rmSync(profile, { recursive: true, force: true }); break; } catch { await sleep(300); } }
  process.exit(code);
}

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
  const stored = () => js(`JSON.parse(localStorage.getItem('speaking-trainer'))`);
  const take = async heard => {
    await js(`window.__say = ${JSON.stringify(heard)}`); await click('#record'); await sleep(60); await click('#record');
    await until(`!document.querySelector('#record')?.classList.contains('on')`, 'take ends');
  };
  await call('Page.enable'); await call('Runtime.enable'); await call('Log.enable');
  await call('Page.addScriptToEvaluateOnNewDocument', { source: FAKES });
  await size(1280, 900); await scheme('light');
  await call('Page.navigate', { url: URL_ }); await sleep(500); await until(`!!document.querySelector('#start')`, 'page opens');

  check('today: first lesson and six steps, grammar among them', /Introducing yourself/.test(await text('.sign')) && /Grammar/.test(await text('.route')) && await js(`document.querySelectorAll('.route li').length`) === 6, await text('.sign'));
  await shot('1-today');
  await click('#start'); await sleep(80);
  check('warm-up: the voice says the word first', (await js(`__spoken`)).at(-1)?.[1] === 'card', await js(`__spoken`));
  const figures = () => js(`[...document.querySelectorAll('.mouth')].map(f => f.innerText.replace(/\\s+/g, ' '))`);
  check('mouth: card shows how to make d', (await figures()).length === 1 && /\/d\//.test((await figures())[0]) && /Voice on/.test((await figures())[0]) && await js(`document.querySelectorAll('.mouth svg').length`) === 2, await figures());
  check('phonetic spelling under both words of a pair', await text('.pair') === 'card\n/kɑːrd/\nnot car /kɑːr/', await text('.pair'));
  const shown = () => js(`[...document.querySelectorAll('.meaning')].filter(x => x.offsetParent).map(x => x.innerText.replace(/\\s+/g, ' ').trim())`);
  const card = async () => (await js(`(() => { const c = document.querySelector('#word'), f = c?.querySelector('.wordface'); if (f) f.hidden = true; const t = c?.innerText ?? ''; if (f) f.hidden = false; return t; })()`)).replace(/\s+/g, ' ').trim(), pictured = sel => js(`(() => { const p = document.querySelector('${sel} .picture'); return !!p && (!!p.querySelector('svg') || !!p.textContent); })()`);
  check('meaning: hidden at first', await js(`document.querySelectorAll('.meaning').length`) === 2 && !(await shown()).length && /Reveal meaning/.test(await text('#reveal')), await text('#main'));
  const quiet = (await js(`__spoken`)).length; await click('#reveal'); check('meaning: both words of a pair, without repeating the voice', (await shown()).join('|') === '💳 card /kɑːrd/ cái thẻ|🚗 car /kɑːr/ xe ô tô' && await pictured('.meanings') && /Hide meaning/.test(await text('#reveal')) && (await js(`__spoken`)).length === quiet, await shown());
  await shot('25-meaning-pair'); await key('v'); check('meaning: V hides it again', !(await shown()).length && /Reveal meaning/.test(await text('#reveal')), await shown()); 
  await click('.versus button'); check('word: the other word of the pair is explained', await card() === '🚗 car /kɑːr/ xe ô tô ×' && await pictured('#word') && (await js(`__spoken`)).at(-1)[1] === 'car', await card());
  check('face: beside the item and in the word card', await js(`!!document.querySelector('.facebox svg.face') && !!document.querySelector('#word .wordface svg.face') && /Again/.test(document.querySelector('#word .wordface').innerText)`), '');
  {
    const lips = () => js(`document.querySelector('.facebox .o').getAttribute('d')`), still = await lips();
    await js('window.__speakMs = 900'); await click('#listen'); await sleep(300);
    check('face: the mouth moves with the voice and names the sound', await lips() !== still && /^\/.+\/$/.test(await text('.facebox .face-now')) && await text('#word .face-now') === '', await text('.facebox .face-now'));
    await click('#word .again button'); await sleep(300); check('face: Again in the card moves only the card face', /^\/.+\/$/.test(await text('#word .face-now')) && await text('.facebox .face-now') === '', await text('#word .face-now')); await sleep(1100);
    await click('#listen'); await sleep(300);
    await shot('27-face'); await sleep(1100);
    check('face: back at rest when the voice ends', await lips() === still && await text('.facebox .face-now') === '', await lips());
    await js('window.__speakMs = 0');
  }
  await key('v'); check('word: no double card when the meaning is revealed', await js(`!document.querySelector('#word')`), await card());
  await take('car|card'); check('meaning: a try leaves it open', (await shown()).length === 2, await shown()); check('pair: hearing the other word', /sounded like “car”/.test(await text('#feedback')), await text('#feedback'));
  await shot('2-pair');
  await take('cart|card'); check('pair: the word among the other guesses is close', /Close/.test(await text('#feedback')), await text('#feedback'));
  await take('card'); check('pair: clear', /Clear/.test(await text('#feedback')), await text('#feedback'));
  check('compare is available after a take', await js(`!document.querySelector('#compare').disabled`), '');
  await js(`window.__played = []; HTMLMediaElement.prototype.play = function () { __played.push(this.src); setTimeout(() => this.onended?.(), 5); return Promise.resolve(); }`);
  const voiced = (await js(`__spoken`)).length; await key('p'); await sleep(50); check('play me: P plays only the last recording, without the voice', await js(`__played.length === 1 && __played[0].startsWith('blob:')`) && (await js(`__spoken`)).length === voiced, await js(`__played`));
  await key('n'); await sleep(30); check('meaning: hidden again for the next word', !(await shown()).length && /Reveal/.test(await text('#reveal')), await shown()); check('N goes on', (await text('.target')).startsWith('car\n'), await text('.target'));
  check('mouth: car ends on its vowel', /ends on the vowel/.test(await text('.tip')), await text('.tip'));
  await take(''); check('silence is not counted', /No words came through/.test(await text('#feedback')) && (await stored()).current.results[1] === undefined, await stored());
  await js(`window.__fail = 'mic'`); await take('car'); check('blocked microphone: explained, self-rating offered', /microphone/.test(await text('#feedback')) && await js(`document.querySelectorAll('.rate button').length`) === 2, await text('#feedback'));
  await js(`window.__fail = 'network'`); await take('car'); check('no recogniser: recording can still be compared', /didn’t answer/.test(await text('#feedback')) && await js(`!document.querySelector('#compare').disabled`), await text('#feedback'));
  await js(`document.querySelector('.rate button').click(); window.__fail = ''`); check('self-rating counts as an attempt', (await stored()).current.results[1] === null, await stored());

  for (let i = 1; i < 9; i++) await click('#next');
  check('repeat step begins', await text('#line') !== '' && /1 of 6/.test(await text('.cue')), await text('.cue'));
  check('phonetic spelling under each word of a sentence', await js(`[...document.querySelectorAll('#line .phon')].map(x => x.innerText).join(' ')`) === '/haɪ/ /aɪ/ /dʒʌst/ /dʒɔɪnd/ /ðə/ /ˈfɜːrmwer/ /tiːm/', await text('#line'));
  await take('hi I just joined the film team'); check('sentence: marked word with what was heard', await text('.word.wrong') === 'firmware' && /heard “film”/.test(await text('#line')) && /6 of 7 words clear/.test(await text('#feedback')), await text('#main'));
  await click('#reveal'); check('meaning: sentence', (await shown()).join() === 'Chào, tôi vừa vào đội firmware.', await shown()); await shot('3-sentence');
  await js(`[...document.querySelectorAll('#line .word')].find(x => x.innerText === 'firmware').click()`); check('word: selecting one in a sentence shows its meaning and picture', /^firmware .*phần mềm nhúng/.test(await card()) && await pictured('#word'), await card()); await shot('26-word');
  await js(`document.querySelector('#line .word.light').click()`); check('word: small words are explained too, one card at a time', /^I .*tôi/.test(await card()) && await js(`document.querySelectorAll('.card').length`) === 1, await card());
  await click('#word button[aria-label=Close]'); check('word: the card can be closed', await js(`!document.querySelector('#word')`), ''); await js(`document.querySelector('#line .word').click()`);
  await click('#back'); await click('#next'); check('word: gone on the next item', await js(`!document.querySelector('#word')`), ''); check('back and forward', /1 of 6/.test(await text('.cue')), await text('.cue'));

  await call('Page.reload'); await sleep(400); await until(`!!document.querySelector('#start')`, 'reload');
  check('a session can be continued after a reload', await text('#start') === 'Continue', await text('#start'));
  await click('#start');
  const l = LESSONS[0];
  for (const s of l.repeat) { await take(s); check(`clear: ${s}`, /Every word was clear/.test(await text('#feedback')), await text('#feedback')); await click('#next'); }
  check('work grammar: the pattern and a cue, the sentence hidden', (await text('.pattern')).includes(l.grammar.name) && (await text('.prompt')).includes(l.grammar.drills[0].cue) && await text('#line') === '', await text('#main'));
  for (const d of l.grammar.drills) { await take(d.text); await click('#next'); }
  await sleep(60); check('role-play: the other person speaks with another voice', (await js(`__spoken`)).at(-1)[0] !== (await js(`__spoken`))[0][0] && (await js(`__spoken`)).at(-1)[1] === l.role.turns[0].them, (await js(`__spoken`)).at(-1));
  check('role-play: phonetic spelling under the other person’s words', await js(`[...document.querySelectorAll('.them rt')].slice(0, 4).map(x => x.textContent).join(' ')`) === '/haɪ/ /aɪ/ /doʊnt/ /θɪŋk/', await text('.them'));
  await js(`document.querySelectorAll('.them .tap')[4].click()`); check('word: also in what the other person says', /^we've .*chúng tôi đã/.test(await card()) && await js(`!!document.querySelector('.them #word')`), await card()); check('meaning: role-play starts hidden', !(await shown()).length, await shown()); await click('#reveal'); check('meaning: role-play situation, other person and answer', (await shown()).join('|') === 'Bạn gặp một đồng nghiệp trong ngày đầu đi làm.|Chào! Hình như chúng ta chưa gặp nhau. Bạn là người mới à?|Vâng, tôi bắt đầu ở đội firmware tuần này.', await shown()); await shot('4-role');
  for (const t of l.role.turns) { await take(t.you); await click('#next'); }
  const under = sel => js(`[...document.querySelectorAll('${sel} rt')].map(x => x.textContent).join(' ')`);
  check('free talk: phonetic spelling under the question and the hints', (await under('.question')).startsWith('/huː/ /ər/ /juː/ /ənd/') && (await under('.hints')).startsWith('/jɔːr/ /roʊl/'), [await under('.question'), await under('.hints')]);
  await click('#reveal'); check('meaning: question and hints', (await shown()).length === 4, await shown()); await shot('5a-question'); await click('#reveal');
  await take('I am an engineer'); check('free talk: too short', /That was short/.test(await text('#feedback')), await text('#feedback'));
  await js(`window.__say = ${JSON.stringify(l.talk.sample)}`); await click('#record'); await sleep(5400); await click('#record'); await until(`!document.querySelector('#record').classList.contains('on')`, 'talk ends'); check('free talk: transcript, pace and fillers', /Words per minute/.test(await text('#feedback')) && /Sample answer/.test(await text('#feedback')), await text('#feedback'));
  await js(`document.querySelector('.sample').open = true`); check('free talk: phonetic spelling in the sample', await js(`document.querySelectorAll('.sample rt').length`) === l.talk.sample.split(' ').length, await text('.sample'));
  check('meaning: hidden in the sample too', !(await shown()).length, await shown()); await click('#reveal'); check('meaning: sample answer', (await shown()).length === 5 && /kỹ sư phần mềm nhúng/.test((await shown()).at(-1)), await shown()); await shot('5-talk');
  await click('#next'); const words = []; while (await js(`document.querySelector('#main').className`) === 'practice' && words.length < 10) { const w = await text('#line .word'); words.push(w); await click('#reveal'); if ((await shown()).length !== 1 || !(await shown())[0]) check('meaning: review word ' + w, false, await shown()); await take(w); await click('#next'); }
  check('review: today’s missed words', words.length === 2 && words.includes('card') && words.includes('firmware'), words);
  check('summary: streak of one and words for tomorrow', /1 day in a row/.test(await text('#main')) && /firmware/.test(await text('.words')), await text('#main'));
  await shot('6-summary');
  check('rewards: the first session gives XP, the first badge and confetti', /^\+\d+ XP$/.test(await text('.gain')) && /First session/.test(await text('#reward')) && /3 days in a row/.test(await text('#reward')) === false && await js(`!!document.querySelector('.confetti')`), await text('#main'));
  const s = await stored(); check('session is stored', s.history.length === 1 && s.history[0].lesson === 1 && s.history[0].score > 80 && s.current === null, s);

  await click('.words button'); check('word: also in the word lists', await pictured('#word') || (await card()).length > 5, await card()); await click('.go'); check('today: next lesson, streak kept', /The daily stand-up/.test(await text('.sign')) && /Done for today/.test(await text('aside')), await text('#main'));
  await tab('Lessons'); await click('#level2'); await tab('Today'); check('levels: Today follows the chosen level', /Level 2/.test(await text('.plate')) && /Explaining a bug/.test(await text('.sign')), await text('.sign')); await tab('Lessons'); await click('#level1'); await tab('Today'); check('levels: and back', /Level 1/.test(await text('.plate')) && /stand-up/.test(await text('.sign')), await text('.sign'));
  check('vocabulary: nothing due yet, so Today doesn’t mention it', await js(`!document.querySelector('#vocabDue')`), '');
  await tab('Vocabulary'); check('vocabulary: new words from the finished lesson', /Learn 10 new words/.test(await text('#quiz')), await text('#main')); await click('#quiz'); await sleep(40);
  check('vocabulary: asks by meaning, without giving the word away', /xin chào|chào/.test(await text('.ask')) && await js(`!/\\bhi\\b/i.test(document.querySelector('#main').innerText)`) && await js(`document.querySelectorAll('.blank').length`) === 1 && await js(`document.querySelector('#top').hidden`), await text('#main')); await shot('27-vocab');
  const asked = (await js(`__spoken`)).length; await take('moon|hello'); check('vocabulary: another word with the same meaning', /“hello” has this meaning too/.test(await text('#feedback')) && (await js(`__spoken`)).length === asked, await text('#feedback'));
  await key('h'); check('vocabulary: hint', await text('.blank') === 'h …', await text('.blank'));
  await take('moon'); check('vocabulary: a wrong word isn’t counted', /heard “moon”/.test(await text('#feedback')) && !Object.keys((await stored()).vocab).length, await stored());
  await take('high|hi'); check('vocabulary: right', /Right/.test(await text('#feedback')) && await text('#gap') === 'Hi, I just joined the firmware team.' && await pictured('#feedback') && (await js(`__spoken`)).at(-1)[1] === 'hi', await text('#main')); await key('n');
  await key('a'); check('vocabulary: the answer, then the learner decides', /just/.test(await text('#feedback')) && await js(`!!document.querySelector('#knew') && !!document.querySelector('#forgot')`), await text('#main')); await shot('28-vocab-answer'); await key('f');
  await js(`window.__fail = 'mic'`); await take('x'); check('vocabulary: works without a microphone', /Show answer/.test(await text('#feedback')) && await js(`!document.querySelector('#answer').disabled`), await text('#feedback')); await js(`window.__fail = ''`);
  for (let i = 0; i < 8; i++) { await key('a'); await key('k'); }
  check('vocabulary: a forgotten word is asked again at the end', /11 of 11/.test(await text('.count')), await text('#main')); await key('a'); check('vocabulary: and it is the same word', /just/.test(await text('#feedback')), await text('#feedback')); await key('k');
  const vocab = (await stored()).vocab; check('vocabulary: end of the round', /9 of 10 words known/.test(await text('#main')) && vocab.just.box === 0 && vocab.hi.box === 1 && Object.keys(vocab).length === 10, vocab); await shot('29-vocab-end');
  await js(`(() => { const d = JSON.parse(localStorage.getItem('speaking-trainer')); d.vocab.just.due = d.vocab.hi.due = '2020-01-01'; localStorage.setItem('speaking-trainer', JSON.stringify(d)); })()`); await call('Page.reload'); await sleep(400); await until(`!!document.querySelector('#start')`, 'reload');
  check('vocabulary: due words are shown on Today', /2 words to review/.test(await text('#vocabDue')), await text('aside'));
  await scheme('dark'); await shot('7-today-dark');
  await click('#start'); for (let i = 0; i < 9; i++) await click('#next'); await take('yesterday I finished the drive test'); await shot('8-sentence-dark'); await scheme('light');
  await js(`document.querySelector('.bar .quiet').click()`);
  await tab('Lessons'); const listed = () => js(`[...document.querySelectorAll('ol.lessons .num')].map(x => Number(x.innerText))`), basic = await listed(); await click('#level2'); const harder = await listed(); await click('#level3'); const hardest = await listed(); await shot('35-level3'); await click('#level2'); check('levels: choosing one lists its lessons and is kept', basic.length > 15 && harder.length > 15 && hardest.length === 15 && new Set([...basic, ...harder, ...hardest]).size === 60 && (await stored()).settings.level === 2 && await js(`document.querySelector('#level2').getAttribute('aria-pressed')`) === 'true', [basic, harder]); await shot('33-level2'); await click('#level1'); check('lessons: first one scored', /1 of/.test(await text('#level1')) && /%/.test(await text('.lessons .mark')), await text('.lessons'));
  await shot('9-lessons'); await lesson(31); check('new lessons: 31 starts with the third warm-up set of its sound', await text('.plate') === '' && (await text('.target')).startsWith('feet'), await text('#main')); for (let i = 0; i < 9; i++) await click('#next'); await click('#reveal'); await shot('32-lesson31'); await js(`document.querySelector('.bar .quiet').click()`); await tab('Lessons');
  await lesson(14); check('stress lesson shows the stressed part', await text('.single .word') === 'de·vice' && await text('.single .word b') === 'vice', await text('#line')); await click('#reveal'); check('meaning: stress word', (await shown()).join() === 'device /dɪˈvaɪs/ thiết bị', await shown());
  for (let i = 0; i < 30 && await js(`document.querySelector('#main').className`) === 'practice'; i++) await click('#next');
  check('a skipped session does not count', /fewer than five/.test(await text('#main')) && (await stored()).history.length === 1, await text('#main'));
  await tab('Settings'); await shot('10-settings');
  await js(`(() => { const e = document.querySelector('#rate'); e.value = '1'; e.dispatchEvent(new Event('change')); })()`); check('settings: speed is used and kept', (await js(`__spoken`)).at(-1)[2] === 1 && (await stored()).settings.rate === 1, await stored());
  await click('#phon'); check('settings: phonetic spelling can be hidden', (await stored()).settings.phon === false, await stored()); await click('#phon');
  const restore = body => js(`(async () => { const d = new DataTransfer(); d.items.add(new File([${JSON.stringify(body)}], 'b.json')); const f = document.querySelector('#file'); f.files = d.files; f.dispatchEvent(new Event('change')); await new Promise(r => setTimeout(r, 100)); })()`);
  await restore('nonsense'); check('restore: a wrong file is refused', /not a speaking trainer backup/.test(await text('#status')) && (await stored()).history.length === 1, await text('#status'));
  await restore(JSON.stringify({ ...s, history: [...s.history, { ...s.history[0], lesson: 2 }] })); check('restore: a backup is loaded', /Restored 2 sessions/.test(await text('#status')) && (await stored()).history.length === 2, await text('#status'));

  const other = `(() => { const f = document.createElement('iframe'); f.src = 'icon.svg'; return new Promise(r => { f.onload = () => { const st = f.contentWindow.localStorage, d = JSON.parse(st.getItem('speaking-trainer')); d.history.push({ ...d.history[0], lesson: 3 }); st.setItem('speaking-trainer', JSON.stringify(d)); f.remove(); setTimeout(r, 100); }; document.body.append(f); }); })()`;
  await tab('Lessons'); await js(other); check('two tabs: progress from the other tab shows up', await js(`[...document.querySelectorAll('.lessons .mark')].filter(m => m.innerText).length`) === 3, await text('.lessons'));
  await call('Page.reload'); await sleep(400); await until(`!!document.querySelector('#start')`, 'reload'); check('two tabs: closing one keeps the other’s progress', (await stored()).history.length === 3, await stored());

  await tab('Sounds'); check('sounds: every mouth shape, each can be heard', await js(`document.querySelectorAll('.mouth').length`) === 18 && await js(`document.querySelectorAll('.mouth button').length`) === 18, await text('#main'));
  await js(`[...document.querySelectorAll('.mouth button')].find(b => /think/.test(b.innerText)).click()`); check('sounds: the example is spoken', (await js(`__spoken`)).at(-1)[1] === 'think', (await js(`__spoken`)).at(-1));
  await size(1280, 1000); await shot('13-sounds'); await tab('Lessons'); await lesson(4); check('mouth: think and its partner side by side', (await figures()).length === 2, await figures()); await shot('14-mouth-pair');
  const live = () => js(`(window.__cams ?? []).filter(t => t.readyState === 'live').length`), playing = `(() => { const v = document.querySelector('.mirror video'); return !!v && !v.closest('[hidden]') && v.videoWidth > 0 && !v.paused; })()`;
  check('mirror: the camera is off until asked for', await live() === 0 && await js(`!window.__asked`), '');
  await js(`window.__noCam = 'NotAllowedError'`); await key('m'); await sleep(50); check('mirror: a blocked camera is explained', /address bar/.test(await text('.mirror-control')) && await text('#mirror span') === 'Turn on mirror', await text('.mirror-control'));
  await js(`window.__noCam = 'NotReadableError'`); await click('#mirror'); await sleep(50); check('mirror: a busy camera is explained', /another program/i.test(await text('.mirror-control')), await text('.mirror-control'));
  await js(`window.__noCam = 'NotFoundError'`); await click('#mirror'); await sleep(50); check('mirror: no camera is explained', /No camera/.test(await text('.mirror-control')), await text('.mirror-control'));
  await js(`window.__noCam = ''`); const voiceBefore = (await js(`__spoken`)).length; await click('#mirror'); await until(playing, 'mirror plays');
  check('mirror: one camera, no microphone, next to the model shape', await live() === 1 && await js(`__asked.every(a => a.audio !== true)`) && await js(`document.querySelector('.mouths').children[1].matches('.mirror')`), await js(`document.querySelector('.mouths').innerHTML.slice(0, 80)`));
  check('mirror: the item itself is left alone', (await js(`__spoken`)).length === voiceBefore && await text('#mirror span') === 'Turn off mirror', '');
  await shot('19-mirror');
  await take('thin'); await click('#next'); await sleep(150); check('mirror: stays on for the next word, without asking again', await js(playing) && await live() === 1 && await js(`__asked.length`) === 4, await js(`__asked.length`));
  await click('#mirror'); check('mirror: turning it off stops the camera', await live() === 0 && await js(`document.querySelector('.mirror').hidden`), await live());
  await click('#mirror'); await until(playing, 'mirror plays again'); for (let i = 0; i < 8; i++) await click('#next'); check('mirror: the camera stops where there are no shapes', /1 of 6/.test(await text('.cue')) && await live() === 0, [await text('.cue'), await live()]);
  await js(`document.querySelector('.bar .quiet').click()`); await tab('Sounds'); await js(`window.__slowCam = 150`); await click('#mirror'); await tab('Today'); await sleep(300); check('mirror: leaving while the camera starts stops it too', await live() === 0, await live());
  await js(`window.__slowCam = 0`); await tab('Sounds'); await key('m'); await until(playing, 'mirror on Sounds, by key'); await js(`scrollTo(0, 900)`); await sleep(100); check('mirror: stays in view while scrolling through the sounds', await js(`(() => { const r = document.querySelector('.mirror').getBoundingClientRect(); return r.top >= 0 && r.bottom <= innerHeight; })()`), '');
  await shot('20-mirror-sounds'); await size(390, 850); check('no sideways scrolling: mirror at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await size(1280, 1000);
  await js(`__cams.at(-1).stop(); __cams.at(-1).dispatchEvent(new Event('ended'))`); check('mirror: an unplugged camera closes it', await js(`document.querySelector('.mirror').hidden`) && /stopped/.test(await text('.mirror-control')), await text('.mirror-control'));
  await tab('Lessons'); await lesson(4);
  await scheme('dark'); await shot('15-mouth-dark'); await scheme('light'); await js(`document.querySelector('.bar .quiet').click()`); await tab('Lessons'); await lesson(12); for (let i = 0; i < 2; i++) await click('#next'); await shot('16-mouth-group');
  await size(390, 850); check('no sideways scrolling: mouth shapes at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await shot('17-mouth-narrow'); await js(`document.querySelector('.bar .quiet').click()`);
  for (const w of [1280, 820, 390]) { await size(w, 850); for (const v of ['Today', 'Vocabulary', 'Sounds', 'Lessons', 'Settings']) { await tab(v); check(`no sideways scrolling: ${v} at ${w}`, await js(`document.documentElement.scrollWidth <= innerWidth`), await js(`document.documentElement.scrollWidth`)); } }
  await tab('Vocabulary'); await click('#quiz'); await sleep(40); await shot('30-vocab-narrow'); check('no sideways scrolling: vocabulary question at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await key('a'); check('no sideways scrolling: vocabulary answer at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await shot('31-vocab-narrow-answer'); await js(`document.querySelector('.bar .quiet').click()`); check('vocabulary: a round can be stopped', await js(`!!document.querySelector('#quiz') && !document.querySelector('#top').hidden`), '');
  check('menu: one row at 390', await js(`new Set([...document.querySelectorAll('.tab')].map(t => t.offsetTop)).size`) === 1, '');
  await tab('Today'); await shot('11-today-narrow'); await click('#start'); for (let i = 0; i < 9; i++) await click('#next');
  await click('#reveal'); await js(`document.querySelector('#line .word').click()`); check('no sideways scrolling: practice at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await shot('12-sentence-narrow');
  for (let i = 0; i < 25 && !await js(`!!document.querySelector('.question')`); i++) await click('#next');
  await click('#reveal'); check('no sideways scrolling: free talk at 390', await js(`!!document.querySelector('.question') && document.documentElement.scrollWidth <= innerWidth`), ''); await shot('18-question-narrow');
  await tab('Rewards'); check('rewards: rank, streak, week and the badges, earned or with what is left', /Rank 1/.test(await text('#main')) && /1\/5/.test(await text('.ring')) && await js(`document.querySelectorAll('#badges .badge').length`) === 15 && await js(`document.querySelectorAll('#badges .got').length`) >= 1 && /2 more days in a row/.test(await text('#badges')), await text('#main')); await shot('41-rewards');
  await tab('Settings'); await js(`(() => { const s = document.querySelector('#weekGoal'); s.value = '3'; s.dispatchEvent(new Event('change')); })()`); await tab('Today'); check('rewards: Today shows the weekly goal set in Settings, and the rank', /1\/3/.test(await text('.ring')) && /Rank 1/.test(await text('.board aside')), await text('.board aside'));
  await tab('Settings'); await js(`(() => { const s = document.querySelector('#weekGoal'); s.value = '5'; s.dispatchEvent(new Event('change')); })()`); await tab('Today');
  // two devices: this browser is first one, then, after losing its progress, the other
  const code = v => js(`(() => { document.querySelector('#token').value = ${JSON.stringify(v)}; document.querySelector('#connect').click(); })()`), idle = `!/Syncing/.test(document.querySelector('#sync').innerText)`, gist = () => js(`JSON.parse(Object.values(__gh.gists)[0].files['speaking-trainer.json'].content)`);
  await js(`document.querySelector('.bar .quiet')?.click()`); await size(1280, 1000); check('sync: GitHub isn’t called before it is set up', await js(`__gh.log.length`) === 0, await js(`__gh.log`));
  await tab('Settings'); check('sync: GitHub is folded away at first, the code is hidden while typing, the link asks only for gists', await js(`!document.querySelector('#sync').open && document.querySelector('#token').type`) === 'password' && /gists=write/.test(await js(`document.querySelector('#sync a').href`)), await text('#sync')); await shot('22-sync-off');
  await code('github_pat_wrong_0123456789'); await until(`/didn’t accept/.test(document.querySelector('#sync').innerText)`, 'a wrong code is refused');
  const had = (await stored()).history.length; await code('github_pat_good_0123456789'); await until(`/Last synced/.test(document.querySelector('#sync').innerText)`, 'sync connects');
  check('sync: progress is on GitHub, the code isn’t', (await gist()).history.length === had && !JSON.stringify(await js(`__gh.gists`)).includes('github_pat') && !(await js(`localStorage.getItem('speaking-trainer')`)).includes('github_pat'), await text('#sync')); await shot('23-sync-on');
  await js(`(() => { const g = Object.values(__gh.gists)[0], d = JSON.parse(g.files['speaking-trainer.json'].content); d.history.push({ ...d.history[0], lesson: 9 }); g.files['speaking-trainer.json'].content = JSON.stringify(d); __gh.changed(); })()`);
  await call('Page.reload'); await sleep(500); await until(`!!document.querySelector('#start')`, 'reload'); await until(`JSON.parse(localStorage.getItem('speaking-trainer')).history.length === ${had + 1}`, 'progress from the other device arrives on opening'); check('sync: arrives when the app opens', true);
  await tab('Lessons'); await lesson(5); for (let i = 0; i < 3; i++) { await take('this'); await take('they'); await click('#next'); await take('day'); await click('#next'); }
  for (let i = 0; i < 40 && await js(`document.querySelector('#main').className`) === 'practice'; i++) await click('#next');
  await until(`JSON.parse(Object.values(__gh.gists)[0].files['speaking-trainer.json'].content).history.length === ${had + 2}`, 'a finished session is uploaded'); check('sync: uploaded after a session', true);
  await js(`__gh.offline = true`); await tab('Settings'); await click('#syncNow'); await until(`/can’t be reached/.test(document.querySelector('#sync').innerText)`, 'offline is explained');
  await js(`__gh.offline = false; dispatchEvent(new Event('online'))`); await until(`/Last synced/.test(document.querySelector('#sync').innerText) && !/can’t be reached/.test(document.querySelector('#sync').innerText)`, 'sync: catches up when online again');
  await restore(JSON.stringify({ ...s, history: [{ ...s.history[0], lesson: 22 }] })); check('restore: adds to synced progress instead of replacing it', (await stored()).history.length === had + 3 && /Added/.test(await text('#status')), await text('#status'));
  await until(idle, 'idle'); await click('#disconnect'); check('sync: turning it off removes the code, keeps the progress', await js(`localStorage.getItem('speaking-trainer-sync')`) === null && (await stored()).history.length === had + 3 && await js(`!!document.querySelector('#token')`), await text('#sync'));
  // signing in with Google: the progress in the hidden app folder of Drive; an hour later, one tap
  const drv = () => js(`JSON.parse(Object.values(__gg.files)[0].content)`), gIdle = `!/Syncing/.test(document.querySelector('#google').innerText)`;
  await tab('Settings'); check('google: offered first, GitHub below it', await js(`!!document.querySelector('#google #gSignIn') && document.querySelector('#sync').tagName === 'DETAILS' && document.querySelector('#google').compareDocumentPosition(document.querySelector('#sync')) === 4`), await text('#google')); await shot('37-google-off');
  await click('#gSignIn'); await until(`/Last synced/.test(document.querySelector('#google').innerText)`, 'google: signs in and syncs');
  check('google: progress is in the hidden app folder, the token isn’t', (await drv()).history.length === had + 3 && await js(`Object.values(__gg.files)[0].parents[0]`) === 'appDataFolder' && !(await js(`localStorage.getItem('speaking-trainer')`)).includes('ya29') && /lan@gmail\.com/.test(await text('#google')), await text('#google')); await shot('38-google-on');
  await js(`(() => { const k = 'speaking-trainer-google', c = JSON.parse(localStorage.getItem(k)); c.expires = Date.now() - 1; localStorage.setItem(k, JSON.stringify(c)); })()`);
  await tab('Today'); await js(`dispatchEvent(new Event('online'))`); await until(`!!document.querySelector('#gBanner')`, 'google: asks for one tap when the sign-in has run out'); await shot('39-google-again');
  await click('#gBannerSignIn'); await until(`!document.querySelector('#gBanner')`, 'google: the tap signs in again'); check('google: signing in again doesn’t ask for the account', await js(`__gg.asked.at(-1).prompt`) === '' && await js(`__gg.asked.at(-1).login_hint`) === 'lan@gmail.com', await js(`__gg.asked`));
  await tab('Settings'); await until(gIdle, 'google idle'); await click('#gSignOut'); check('google: signing out forgets the account, keeps the progress', await js(`localStorage.getItem('speaking-trainer-google')`) === null && (await stored()).history.length === had + 3 && await js(`!!document.querySelector('#gSignIn')`), await text('#google'));
  await size(390, 850); await tab('Lessons'); await shot('34-levels-narrow'); await lesson(48); for (let i = 0; i < 9; i++) await click('#next'); await click('#reveal'); await js(`scrollTo(0, 0)`); check('no sideways scrolling: a long sentence at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await shot('36-long-narrow'); await js(`document.querySelector('.bar .quiet').click()`); await tab('Settings'); check('no sideways scrolling: sync at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await shot('24-sync-narrow');

  // scoring of single sounds
  await size(1280, 1000); check('sounds: Azure isn’t called before it is set up', await js(`__az.log.length`) === 0, await js(`__az.log`));
  const azure = (k, r) => js(`(() => { document.querySelector('#azureKey').value = ${JSON.stringify(k)}; document.querySelector('#azureRegion').value = ${JSON.stringify(r)}; document.querySelector('#azureConnect').click(); })()`);
  await tab('Settings'); check('sounds: the key is hidden while typing', await js(`document.querySelector('#azureKey').type`) === 'password', ''); await js(`document.querySelector('#azure').scrollIntoView()`); await shot('35-azure');
  await azure('b'.repeat(32), 'southeastasia'); await until(`/didn’t accept/.test(document.querySelector('#azure').innerText)`, 'sounds: a wrong key is refused'); check('sounds: the region stays after a mistake', await js(`document.querySelector('#azureRegion').value`) === 'southeastasia', '');
  await azure('a'.repeat(32), 'Southeast Asia'); await until(`/Scoring is on/.test(document.querySelector('#azure').innerText)`, 'sounds: a good key is accepted'); check('sounds: the key is not in the progress or on screen', !(await js(`localStorage.getItem('speaking-trainer')`)).includes('aaaaaaaa') && !(await js(`document.body.innerHTML`)).includes('aaaaaaaa'), '');
  check('sounds: the privacy text names Azure', /Azure/.test(await js(`document.querySelector('#main').lastElementChild.innerText`)), await js(`document.querySelector('#main').lastElementChild.innerText`));
  await js(`__az.log.length = 0`); await tab('Lessons'); await lesson(1); const scored = what => until(`!!document.querySelector('.sounds .phone')`, what), chips = () => js(`[...document.querySelectorAll('.sounds .phone')].map(x => x.innerText.replace(/\\s+/g, ' ') + ' ' + x.className)`);
  await js(`__az.weak = { card: { 0: [70, 'k'], 3: [20, 't'] } }`); await take('card'); await scored('sounds: a take is scored');
  check('sounds: one chip per sound with its score', (await chips()).join('|') === 'k 70 phone mid|ɑː 95 phone good|r 95 phone good|d 20 phone bad', await chips());
  check('sounds: the weakest is explained with its mouth shape', /\/d\//.test(await text('#phone')) && /closer to \/t\//.test(await text('#phone')) && await js(`document.querySelectorAll('#phone svg').length`) === 2, await text('#phone')); await js(`document.querySelector('.sounds').scrollIntoView({ block: 'center' })`); await shot('36-sounds');
  check('sounds: the recording arrives as WAV with the text', await js(`__az.log[0].start + __az.log[0].ask.ReferenceText`) === 'RIFFcard', await js(`__az.log`));
  await js(`document.querySelector('.sounds .phone').click()`); check('sounds: another sound can be selected', /\/k\//.test(await text('#phone')) && await js(`document.querySelectorAll('.sounds [aria-pressed=true]').length`) === 1, await text('#phone'));
  await js(`__az.weak = {}`); await take('card'); await scored('sounds: scored again'); check('sounds: all good', /Every sound was good/.test(await text('.sounds')) && await js(`!document.querySelector('#phone')`), await text('.sounds'));
  await js(`__az.status = 429`); await take('card'); await until(`/busy/.test(document.querySelector('#feedback').innerText)`, 'sounds: busy is explained'); check('sounds: word feedback stays', /Clear/.test(await text('#feedback')), ''); await js(`__az.status = 0; document.querySelector('#rescore').click()`); await scored('sounds: the same recording can be scored again');
  await js(`window.__broken = true`); await take('card'); await until(`/can’t be read/.test(document.querySelector('#feedback').innerText)`, 'sounds: an unreadable recording is explained'); await js(`window.__broken = false`);
  await js(`window.__fail = 'network'`); await take('card'); await scored('sounds: scored when only the recogniser fails'); check('no recogniser: Azure judges the word', /Clear/.test(await text('.verdict')) && !/internet/.test(await text('#feedback')) && /Azure checked/.test(await text('#feedback')) && (await stored()).current.results[0] === 100, await text('#feedback'));
  await js(`__az.low = { card: 40 }`); await take('card'); await scored('no recogniser: unclear word'); check('no recogniser: an unclear word', /Not clear yet/.test(await text('.verdict')) && (await stored()).current.results[0] === 0, await text('#feedback')); await js(`__az.low = {}`);
  await js(`__az.silent = true`); await take(''); await until(`/No words came through/.test(document.querySelector('#feedback').innerText)`, 'no recogniser: silence'); await js(`__az.silent = false; __az.offline = true`); await take('card'); await until(`/can’t be reached/.test(document.querySelector('#feedback').innerText)`, 'both fail'); check('both fail: self-rating is offered', await js(`document.querySelectorAll('.rate button').length`) === 2 && /didn’t answer/.test(await text('.verdict')), await text('#feedback')); await js(`__az.offline = false`);
  await js(`navigator.brave = {}; __az.offline = true`); await take('card'); await until(`/Brave/.test(document.querySelector('.verdict')?.innerText)`, 'Brave is named'); await js(`delete navigator.brave; __az.offline = false; window.__fail = ''`);
  const sent = await js(`__az.log.length`); await take(''); await sleep(100); check('sounds: silence isn’t sent', await js(`__az.log.length`) === sent, '');
  await js(`__az.delay = 300`); await take('card'); await click('#next'); await sleep(500); check('sounds: a late score doesn’t appear on the next word', await js(`!document.querySelector('.sounds')`), ''); await js(`__az.delay = 0`);
  for (let i = 1; i < 9; i++) await click('#next'); await js(`__az.weak = { firmware: { 0: [40, 'd'] }, the: { 1: [65, 'ə'] } }; __az.missed = ['just']`); await take('hi I just joined the firmware team'); await scored('sounds: sentence'); check('sounds: every word of a sentence, also one left out', await js(`document.querySelectorAll('.sounds .spoken').length`) === 7 && /not heard/.test(await text('.sounds')), await text('.sounds')); await js(`document.querySelector('.sounds').scrollIntoView({ block: 'center' })`); await shot('37-sounds-sentence');
  await js(`window.__fail = 'network'; __az.low = { team: 30 }`); await take('x'); await until(`/5 of 7 words clear/.test(document.querySelector('#feedback').innerText)`, 'no recogniser: sentence'); check('no recogniser: unclear and left out words are marked', await text('.word.wrong') === 'team.' && /not clear/.test(await text('#line')) && await text('.word.missed') === 'just', await text('#line')); await shot('41-azure-words'); await js(`window.__fail = ''; __az.low = {}`);
  await size(390, 850); check('no sideways scrolling: sounds at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), await js(`[...document.querySelectorAll('#main *')].filter(e => e.getBoundingClientRect().right > innerWidth).map(e => e.tagName + '.' + e.className + '#' + e.id + ' ' + e.getBoundingClientRect().right)`)); await js(`document.querySelector('.sounds').scrollIntoView()`); await shot('38-sounds-narrow'); await scheme('dark'); await shot('39-sounds-dark'); await scheme('light'); await size(1280, 1000);
  // the browser's own recorder, fed by a tone instead of a microphone
  const real = await js(`(async () => { const { toWav } = await import(new URL('assess.js', location.href)); const ctx = new __RealAudio(), o = ctx.createOscillator(), d = ctx.createMediaStreamDestination(); o.frequency.value = 440; o.connect(d); o.start(); await ctx.resume(); const r = new __RealRecorder(d.stream), parts = []; r.ondataavailable = e => parts.push(e.data); const end = new Promise(f => { r.onstop = f; }); r.start(); await new Promise(f => setTimeout(f, 1000)); r.stop(); await end; ctx.close(); const b = await toWav(URL.createObjectURL(new Blob(parts, { type: r.mimeType }))), v = new DataView(b.buffer); let ups = 0, top = 0; for (let i = 46; i < b.length; i += 2) { const x = v.getInt16(i, true); if (x >= 0 && v.getInt16(i - 2, true) < 0) ups++; top = Math.max(top, x); } return { type: r.mimeType, seconds: (b.length - 44) / 32000, hertz: ups / ((b.length - 44) / 32000), top }; })()`);
  check('sounds: a real recording becomes WAV with the right length and pitch', real.seconds > .7 && real.seconds < 1.4 && Math.abs(real.hertz - 440) < 45 && real.top > 5000, real);
  await js(`document.querySelector('.bar .quiet').click()`); await tab('Settings'); await click('#azureOff'); check('sounds: turning it off removes the key', await js(`localStorage.getItem('speaking-trainer-azure')`) === null && await js(`!!document.querySelector('#azureKey')`), '');

  // a phone: only one part of the browser may use the microphone at a time
  await call('Emulation.setUserAgentOverride', { userAgent: 'Mozilla/5.0 (Linux; Android 15; Pixel 8) AppleWebKit/537.36 Chrome/150.0 Mobile Safari/537.36' });
  await call('Emulation.setTouchEmulationEnabled', { enabled: true }); await size(390, 850); await call('Page.navigate', { url: 'about:blank' }); await sleep(200); await call('Storage.clearDataForOrigin', { origin: new URL(URL_).origin, storageTypes: 'local_storage' });
  await call('Page.navigate', { url: URL_ }); await sleep(400); await until(`!!document.querySelector('#start')`, 'phone opens'); await js(`window.__endsItself = true`); await click('#start'); await sleep(50);
  await js(`window.__say = 'card'`); await click('#record'); await until(`/Clear/.test(document.querySelector('#feedback').innerText)`, 'a take on a phone ends by itself');
  check('phone: recognises without recording at the same time', await js(`!window.__mics`), await js(`window.__mics`));
  await js(`window.__fail = 'not-allowed'`); await click('#record'); await until(`/microphone/.test(document.querySelector('#feedback').innerText)`, 'phone: blocked microphone is explained'); await js(`window.__fail = ''`);
  await click('#compare'); await until(`/Now you/.test(document.querySelector('#feedback').innerText)`, 'phone: compare asks the learner to speak'); check('phone: compare records separately, with a stop button', await js(`__mics`) === 1 && await text('#recordText') === 'Stop', await text('#recordText'));
  await click('#record'); await until(`!!document.querySelector('#mine')`, 'phone: own voice can be played'); check('phone: ready again after comparing', await text('#recordText') !== 'Stop' && await js(`!document.querySelector('#record').disabled && !document.querySelector('#next').disabled`), await text('#recordText'));
  await click('#compare'); await until(`/Now you/.test(document.querySelector('#feedback').innerText)`, 'compare again'); await js(`document.querySelector('.bar .quiet').click()`); await sleep(100); check('phone: leaving while comparing is safe', await js(`document.querySelector('#main').className`) === 'today', '');
  await click('#start'); for (let i = 0; i < 25 && !await js(`!!document.querySelector('.question')`); i++) await click('#next');
  await js(`window.__say = ${JSON.stringify(l.talk.sample)}`); await click('#record'); await sleep(700); check('phone: free talk goes on when the service pauses', await text('#recordText') === 'Stop', await text('#recordText')); await click('#record'); await until(`/Sample answer/.test(document.querySelector('#feedback').innerText)`, 'phone: free talk ends');
  check('phone: no play button for an answer that isn’t recorded', await js(`!document.querySelector('#compare')`), ''); await shot('21-phone');
  await js(`document.querySelector('.bar .quiet').click()`); await tab('Settings'); await azure('a'.repeat(32), 'southeastasia'); await until(`/Scoring is on/.test(document.querySelector('#azure').innerText)`, 'phone: key accepted'); await tab('Lessons'); await lesson(1); check('phone: the button says what it does', /Check sounds/.test(await text('#compare')), await text('#compare'));
  await js(`__az.weak = { card: { 3: [20, 't'] } }`); await click('#compare'); await until(`/Now you/.test(document.querySelector('#feedback').innerText)`, 'phone: asks to speak'); await click('#record'); await scored('phone: sounds are scored'); check('phone: own voice and scores together', await js(`!!document.querySelector('#mine')`) && /closer to/.test(await text('#phone')), await text('#feedback')); await js(`document.querySelector('.sounds').scrollIntoView()`); await shot('40-sounds-phone');
  // the dental course on an iPhone: its own link, title, progress and the Say-it step
  const d1 = PACKS.dental.lessons[0], cue = () => text('.cue h1');
  await call('Emulation.setUserAgentOverride', { userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1' });
  await call('Page.navigate', { url: 'about:blank' }); await sleep(200); await call('Storage.clearDataForOrigin', { origin: new URL(URL_).origin, storageTypes: 'local_storage' });
  await call('Page.navigate', { url: URL_ + '?course=dental' }); await sleep(400); await until(`!!document.querySelector('#start')`, 'dental opens');
  check('dental: own name, first lesson, Say it instead of free talk', await text('.brand') === 'Dental English' && await js('document.title') === 'Dental English' && await js(`document.querySelector('meta[name="apple-mobile-web-app-title"]').content`) === 'Dental English' && /Welcome to the clinic/.test(await text('.sign')) && /Say it in English/.test(await text('.route')) && !/Free talk/.test(await text('.route')) && /Grammar/.test(await text('.route')), await text('.sign'));
  await shot('50-dental-today');
  await tab('Lessons'); check('dental: its own levels', /Front desk/.test(await text('.levels')) && !/Advanced/.test(await text('.levels')), await text('.levels')); await tab('Today');
  await js('window.__endsItself = true'); await click('#start'); await sleep(50);
  check('dental: progress kept apart from the work course', await js(`localStorage.getItem('speaking-trainer')`) === null && JSON.parse(await js(`localStorage.getItem('speaking-trainer-dental')`)).current.lesson === 1, '');
  for (let i = 0; i < 30 && await cue() !== 'Listen, then say it'; i++) await click('#next');
  check('dental: the meaning is shown without asking', (await text('#main')).includes(VI.dental.meaning(d1.repeat[0])) && /Hide meaning/.test(await text('#reveal')), await text('#main'));
  const g1 = d1.grammar, g0 = g1.drills[0];
  for (let i = 0; i < 30 && await cue() !== 'Say it with the pattern'; i++) await click('#next');
  check('dental grammar: the pattern, the cue and the Vietnamese, not the English', (await text('.pattern')).includes(g1.name) && (await text('.pattern')).includes(g1.model.vi) && (await text('.prompt')).includes(g0.cue) && (await text('#main')).includes(g0.vi) && await text('#line') === '' && !!await js(`document.querySelector('#answer')`), await text('#main'));
  await shot('51a-dental-grammar'); check('no sideways scrolling: grammar at 390', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await size(1280, 900); await shot('51b-dental-grammar-wide'); await size(390, 850);
  await js(`window.__say = ${JSON.stringify(g0.text)}`); await click('#record'); await until(`/clear/.test(document.querySelector('#feedback').innerText)`, 'dental grammar: judged');
  check('dental grammar: after the try the sentence shows, marked', await js(`document.querySelectorAll('#line .word.ok').length`) === g0.text.split(' ').length, await text('#line'));
  await js("window.__say = ''");
  for (let i = 0; i < 30 && await cue() !== 'Say it in English'; i++) await click('#next');
  check('dental: Say it shows the Vietnamese, not the English', await text('.prompt') === VI.dental.meaning(d1.repeat[d1.recall[0]]) && await text('#line') === '' && !!await js(`document.querySelector('#answer')`), await text('#main'));
  await shot('51-dental-say');
  await js(`window.__say = ${JSON.stringify(d1.repeat[d1.recall[0]])}`); await click('#record'); await until(`/clear/.test(document.querySelector('#feedback').innerText)`, 'dental: say it is judged');
  check('iPhone: the recogniser stops after each sentence (Safari breaks after the first take in continuous mode)', await js('window.__continuous') === false, await js('window.__continuous'));
  check('dental: after the try the English shows, marked', (await text('#line')).includes('welcome') && await js(`document.querySelectorAll('#line .word.ok').length`) > 3, await text('#line'));
  await click('#next'); await click('#answer'); check('dental: Show English reveals the sentence', (await text('#line')).includes(d1.repeat[d1.recall[1]].split(' ')[0]), await text('#line'));
  // listening: a phone call, the booking form, the result
  // the sound and microphone check in Settings
  await js(`document.querySelector('.bar .quiet').click()`); await tab('Settings'); const checkOut = () => text('#checkOut');
  await click('#checkVoice'); await until(`/played to the end/.test(document.querySelector('#checkOut').innerText)`, 'check: the voice is tested');
  check('check: the voice result, with silent-mode advice in Vietnamese', /English voices/.test(await checkOut()) && /im lặng/.test(await checkOut()), await checkOut());
  await js(`window.__say = 'good morning'`); await click('#checkMic'); await until(`/heard: “good morning”/.test(document.querySelector('#checkOut').innerText)`, 'check: the microphone is tested');
  await js(`window.__fail = 'not-allowed'`); await click('#checkMic'); await until(`/failed \\(not-allowed\\)/.test(document.querySelector('#checkOut').innerText)`, 'check: a refused microphone');
  check('check: a refused microphone says where to allow it', /Allow the microphone/.test(await checkOut()) && /Dictation/.test(await checkOut()), await checkOut());
  check('check: the log shows what the recogniser and the voice did', /rec: new, lang/.test(await js(`document.querySelector('ol.events').textContent`)) && /voice: speak/.test(await js(`document.querySelector('ol.events').textContent`)), await js(`document.querySelector('ol.events').textContent`));
  await js(`document.querySelector('#events').open = true`);
  await js(`document.querySelector('#soundCheck').scrollIntoView()`); await shot('53-sound-check'); check('check: no sideways scrolling', await js(`document.documentElement.scrollWidth <= innerWidth`), ''); await js(`window.__fail = ''`);
  await tab('Listening');
  check('listening: twelve phone bookings and eight implant consultations', await js(`document.querySelectorAll('ol.calls button').length`) === 20 && /Implant consultations/.test(await text('#main')), await text('#main'));
  await js(`document.querySelector('ol.calls button').click()`); await sleep(50);
  const c1 = CALLS[0], heardBefore = (await js('__spoken')).length; await click('#play');
  await until(`__spoken.some(s => s[1] === ${JSON.stringify(c1.lines.at(-1)[1])})`, 'listening: the whole call is played');
  const said = (await js('__spoken')).slice(heardBefore), voiceOf = who => new Set(said.filter(s => c1.lines.some(l => l[0] === who && l[1] === s[1])).map(s => s[0]));
  check('listening: two voices, no text before checking', voiceOf('p').size === 1 && voiceOf('c').size === 1 && [...voiceOf('p')][0] !== [...voiceOf('c')][0] && !(await text('#main')).includes(c1.lines[0][1]), said);
  const choose = (i, o) => js(`[...document.querySelectorAll('.booking-field')[${i}].querySelectorAll('.choice')].find(b => b.innerText === ${JSON.stringify(o)}).click()`);
  for (const [i, f] of c1.form.entries()) await choose(i, f.key === 'reason' ? f.options[1] : f.answer);
  await click('#check'); await sleep(50);
  check('listening: right and wrong fields, the transcript after checking', await text('#listenResult') === '3 of 4 right.' && await js(`document.querySelectorAll('.booking-field.wrong').length`) === 1 && /patient/i.test(await text('.transcript .who')) && (await text('.transcript')).includes(c1.lines[0][2]), await text('#main'));
  check('listening: the best score is kept', JSON.parse(await js(`localStorage.getItem('speaking-trainer-dental')`)).listen[1].best === 75, '');
  await shot('52-dental-listening');
  const c13 = CALLS[12]; await click('.bar .quiet'); await js(`[...document.querySelectorAll('ol.calls button')].find(b => b.querySelector('.num').innerText === '13').click()`); await sleep(50);
  check('consultation: its own note, not the booking form', (await text('.booking')).includes('Tooth') && !(await text('.booking')).includes('Name') && /Consultation 1 of 8/.test(await text('.bar')), await text('.booking'));
  for (const [i, f] of c13.form.entries()) await choose(i, f.answer);
  await click('#check'); await sleep(50);
  check('consultation: all right, the consultant speaks in the transcript', await text('#listenResult') === `${c13.form.length} of ${c13.form.length} right.` && /consultant/i.test(await text('.transcript')), await text('#main'));
  await shot('53-dental-consultation');
  await call('Page.navigate', { url: URL_ }); await sleep(400); await until(`!!document.querySelector('#start')`, 'reopen');
  check('dental: remembered when opened without the link', await text('.brand') === 'Dental English', await text('.brand'));
  await call('Page.navigate', { url: URL_ + '?course=work' }); await sleep(400); await until(`!!document.querySelector('#start')`, 'back to work');
  check('dental: ?course=work goes back', await text('.brand') === 'Speaking trainer' && /Introducing yourself/.test(await text('.sign')), await text('.sign'));
  // several people on one device: a name in the link keeps its own progress; the progress without a name can be moved to it once
  await js(`localStorage.setItem('speaking-trainer', JSON.stringify({ v: 1, history: [{ date: '2026-12-01', lesson: 1, score: 80, wpm: 100, secs: 600 }], weak: {}, mastered: [], gone: {}, vocab: {}, listen: {}, current: null, settings: {} }))`);
  await call('Page.navigate', { url: URL_ + '?who=Lan' }); await sleep(400); await until(`!!document.querySelector('#start')`, 'Lan opens');
  check('person: the name is in the header, the progress starts empty', await text('.brand') === 'Speaking trainer · Lan' && await js(`document.title`) === 'Speaking trainer · Lan' && /Introducing yourself/.test(await text('.sign')), await text('.brand'));
  await tab('Settings'); check('person: the page shows its own link', /\?who=Lan$/.test(await js(`document.querySelector('#myLink').href`)), await text('#person')); await shot('40-person');
  await click('#movePerson'); const lan = () => js(`JSON.parse(localStorage.getItem('speaking-trainer-p-lan') ?? 'null')`);
  check('person: the progress without a name moves to Lan once', (await lan())?.history.length === 1 && await js(`localStorage.getItem('speaking-trainer')`) === null && !await js(`!!document.querySelector('#movePerson')`) && /Moved 1 session/.test(await text('#person')), await text('#person'));
  await call('Page.navigate', { url: URL_ }); await sleep(400); await until(`!!document.querySelector('#start')`, 'no name opens'); await tab('Settings');
  await js(`(() => { const i = document.querySelector('#personName'); i.value = 'Minh'; i.dispatchEvent(new Event('input')); })()`);
  check('person: a link is made for a new name; the page without a name is apart', /\?who=Minh$/.test(await js(`document.querySelector('#personLink a')?.href ?? ''`)) && await text('.brand') === 'Speaking trainer' && (await lan()).history.length === 1, await text('#person'));
  check('listening: not in the work course', !/Listening/.test(await text('nav')), await text('nav'));
  check('no script errors', !problems.length, problems);
} catch (e) { console.error(e); failed++; }
console.log(failed ? `\n${failed} failed` : '\nUI smoke test passed');
await finish(failed ? 1 : 0);
