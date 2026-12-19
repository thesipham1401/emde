// Everything that touches audio: the model voice, the recogniser and the recorder.
import { isPhone, langTag, sortVoices } from './device.js';

const Recogniser = () => window.SpeechRecognition ?? window.webkitSpeechRecognition;
export const canRecognise = () => Boolean(Recogniser());

export const englishVoices = () => sortVoices(speechSynthesis.getVoices());
export const onVoices = fn => speechSynthesis.addEventListener?.('voiceschanged', fn);

// What the voice and the recogniser did lately, for the check in Settings.
export const events = [];
const t0 = performance.now();
export function note(what) { events.push(`${((performance.now() - t0) / 1000).toFixed(1)}s ${what}`); if (events.length > 60) events.shift(); }

let current = 0;
export function hush() { current++; speechSynthesis.cancel(); player?.pause(); }

// Resolves when the voice has finished, or was interrupted. onStart, onWord(charIndex) and onEnd follow the voice (for the moving face).
export function speak(text, { voice, rate = 1, onStart, onWord, onEnd } = {}) {
  hush(); const mine = current;
  return new Promise(resolve => {
    const u = new SpeechSynthesisUtterance(text);
    if (voice) u.voice = voice;
    u.lang = langTag(voice);
    u.rate = rate;
    const timer = setTimeout(finish, 6000 + text.length * 150 / rate);      // some voices never report the end
    function finish() { clearTimeout(timer); onEnd?.(); resolve(mine === current); }
    u.onstart = () => { note('voice: start'); onStart?.(); };
    u.onboundary = e => { if (e.name === 'word') onWord?.(e.charIndex); };
    u.onend = () => { note('voice: end'); finish(); };
    u.onerror = e => { note(`voice: error ${e.error}`); finish(); };
    note(`voice: speak "${text.slice(0, 24)}"`);
    speechSynthesis.speak(u);
  });
}

// For the check in Settings: resolves to 'ended', 'no-start' or 'error:<code>'.
export function testVoice(text, voice) {
  hush();
  return new Promise(resolve => {
    const u = new SpeechSynthesisUtterance(text); let started = false;
    if (voice) u.voice = voice;
    u.lang = langTag(voice);
    const timer = setTimeout(() => done(started ? 'ended' : 'no-start'), 8000);
    const done = r => { clearTimeout(timer); u.onstart = u.onend = u.onerror = null; resolve(r); };
    u.onstart = () => { started = true; };
    u.onend = () => done(started ? 'ended' : 'no-start');
    u.onerror = e => done(`error:${e.error ?? 'unknown'}`);
    speechSynthesis.speak(u);
  });
}

// Listens for at most `ms`. Resolves to { heard: 'none' | 'words' | 'silent' | 'error:<code>', text }.
export function testHearing(ms = 6000) {
  hush();
  if (!canRecognise()) return Promise.resolve({ heard: 'none', text: '' });
  return new Promise(resolve => {
    const rec = new (Recogniser())(); let text = '', error = null;
    Object.assign(rec, { lang: 'en-US', continuous: false, interimResults: true });
    const timer = setTimeout(() => { try { rec.stop(); } catch { /* ended */ } }, ms);
    const end = setTimeout(finish, ms + 4000);              // some services never end
    function finish() { clearTimeout(timer); clearTimeout(end); rec.onresult = rec.onerror = rec.onend = null; resolve({ heard: error ? `error:${error}` : text ? 'words' : 'silent', text }); }
    rec.onresult = e => { text = [...e.results].map(r => r[0]?.transcript ?? '').join(' ').trim(); };
    rec.onerror = e => { if (e.error !== 'no-speech') error = e.error ?? 'unknown'; };
    rec.onend = finish;
    try { rec.start(); } catch (e) { error = e.name || 'start'; finish(); }
  });
}

let player;
export function playTake(url) {
  hush(); const mine = current;
  return new Promise(resolve => { player = new Audio(url); player.onended = player.onerror = player.onpause = () => resolve(mine === current); player.play().catch(() => resolve(false)); });
}

// Starts the recorder. stop() resolves to the address of the sound.
async function startRecorder(onLevel) {
  const stream = await navigator.mediaDevices.getUserMedia({ audio: true }), release = () => stream.getTracks().forEach(t => t.stop());
  try {
    const chunks = [], recorder = new MediaRecorder(stream);
    recorder.ondataavailable = e => { if (e.data.size) chunks.push(e.data); };
    const recorded = new Promise(r => { recorder.onstop = r; });
    recorder.start();
    const unmeter = meter(stream, onLevel);
    return { stop: async () => { recorder.stop(); await recorded; unmeter(); release(); return URL.createObjectURL(new Blob(chunks, { type: recorder.mimeType })); } };
  } catch (e) { release(); throw e; }
}

const stopper = () => { let resolve; const s = { halted: false, stop() { s.halted = true; resolve(); } }; s.stopped = new Promise(r => { resolve = r; }); return s; };

// Records without recognising, for at most `max` ms. done resolves to the address of the sound, or null if there is no microphone.
export function startRecording({ max, onLevel = () => {} }) {
  const s = stopper();
  const done = (async () => {
    let recorder; try { recorder = await startRecorder(onLevel); } catch { return null; }
    const timer = setTimeout(s.stop, max);
    await s.stopped; clearTimeout(timer);
    return recorder.stop();
  })();
  return { stop: s.stop, done };
}

/* Recognises one take, and on a PC records it at the same time. On a phone only one of the two can have the microphone, so url is null.
   quiet: stop by itself after this many ms without new words (0: never).  max: longest take in ms.
   done resolves to { text, guesses, seconds, url, problem }, problem being null, 'mic' (no microphone) or 'service' (no recognition). */
export function startTake({ lang = 'en-US', quiet = 2000, max = 20000, onText = () => {}, onFail = () => {}, onStop = () => {}, onLevel = () => {} }) {
  const s = stopper(), phone = isPhone(), nothing = problem => ({ text: '', guesses: [], seconds: 0, url: null, problem });

  const done = (async () => {
    let recorder = null;
    if (!phone) { try { recorder = await startRecorder(onLevel); } catch { return nothing('mic'); } }
    if (s.halted) { if (recorder) URL.revokeObjectURL(await recorder.stop()); return nothing(null); }
    const began = performance.now();

    let problem = canRecognise() ? null : 'service', before = '', now = '', guesses = [], first = 0, last = 0, rec, ended = Promise.resolve();
    const text = () => `${before} ${now}`.trim();
    const fail = why => { problem = why; if (phone) s.stop(); else onFail(); };                      // without a recording there is nothing left to wait for
    const listen = () => {
      rec = new (Recogniser())(); Object.assign(rec, { lang, continuous: !phone, interimResults: true, maxAlternatives: 5 });      // Android repeats words in continuous mode; iPhone Safari stops hearing after the first take
      ended = new Promise(resolve => {
        rec.onresult = e => {
          const results = [...e.results].filter(r => r[0]?.transcript.trim());       // the service sends empty results in between
          now = results.map(r => r[0].transcript.trim()).join(' ').trim();
          guesses = results.length === 1 ? [...results[0]].map(a => a.transcript.trim()).filter(Boolean) : [];
          if (now) { last = performance.now(); first ||= last; onText(text()); }
          note(`rec: result "${now.slice(0, 24)}"`);
        };
        for (const ev of ['start', 'audiostart', 'soundstart', 'speechstart', 'speechend', 'audioend', 'nomatch']) rec.addEventListener?.(ev, () => note(`rec: ${ev}`));
        rec.onspeechstart = () => { first ||= performance.now(); };
        rec.onerror = e => { note(`rec: error ${e.error}`); if (!['no-speech', 'aborted'].includes(e.error)) fail(phone && ['not-allowed', 'audio-capture'].includes(e.error) ? 'mic' : 'service'); };
        rec.onend = () => {
          note('rec: end'); resolve();
          if (s.halted || problem) return;
          if (phone && quiet) { s.stop(); return; }                                  // a phone notices the end of a sentence itself
          before = text(); now = ''; setTimeout(() => { if (!s.halted) listen(); }, 100);      // the service closes long sessions: carry on
        };
      });
      note(`rec: new, lang ${lang}, continuous ${rec.continuous}`);
      try { rec.start(); } catch (e) { note(`rec: start threw ${e.name}`); fail('service'); }
    };
    if (!problem) listen(); else if (phone) s.stop(); else onFail();

    const watch = setInterval(() => {
      const t = performance.now();
      if (t - began > max || (!problem && quiet && (last ? t - last > quiet : t - began > 9000))) s.stop();
    }, 100);
    await s.stopped;
    note(`take: stopped after ${((performance.now() - began) / 1000).toFixed(1)}s`);
    clearInterval(watch);
    const end = performance.now(); onStop();
    const url = recorder && await recorder.stop();
    if (rec) { try { rec.stop(); } catch { /* already ended */ } await Promise.race([ended, new Promise(r => setTimeout(r, 4000))]); rec.onresult = rec.onend = rec.onerror = null; }
    const heard = text();
    return { text: heard, guesses: before ? [heard] : guesses.length ? guesses : heard ? [heard] : [], seconds: first ? (end - first) / 1000 : 0, url, problem };
  })();
  return { stop: s.stop, done };
}

function meter(stream, onLevel) {
  let ctx; try { ctx = new AudioContext(); } catch { return () => {}; }
  const node = ctx.createAnalyser(), data = new Float32Array(node.fftSize); let frame;
  try { ctx.createMediaStreamSource(stream).connect(node); } catch { ctx.close(); return () => {}; }
  const tick = () => { node.getFloatTimeDomainData(data); onLevel(Math.min(1, Math.sqrt(data.reduce((a, x) => a + x * x, 0) / data.length) * 6)); frame = requestAnimationFrame(tick); };
  tick();
  return () => { cancelAnimationFrame(frame); onLevel(0); ctx.close(); };
}
