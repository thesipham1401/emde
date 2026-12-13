// Everything that touches audio: the model voice, the recogniser and the recorder.
const Recogniser = () => window.SpeechRecognition ?? window.webkitSpeechRecognition;
export const canRecognise = () => Boolean(Recogniser());

const rank = v => (/natural/i.test(v.name) ? 0 : 2) + (v.lang.replace('_', '-') === 'en-US' ? 0 : 1);
export const englishVoices = () => speechSynthesis.getVoices().filter(v => /^en\b/i.test(v.lang)).sort((a, b) => rank(a) - rank(b) || a.name.localeCompare(b.name));
export const onVoices = fn => speechSynthesis.addEventListener('voiceschanged', fn);

let current = 0;
export function hush() { current++; speechSynthesis.cancel(); player?.pause(); }

// Resolves when the voice has finished, or was interrupted.
export function speak(text, { voice, rate = 1 } = {}) {
  hush(); const mine = current;
  return new Promise(resolve => {
    const u = new SpeechSynthesisUtterance(text);
    if (voice) { u.voice = voice; u.lang = voice.lang; } else u.lang = 'en-US';
    u.rate = rate;
    const timer = setTimeout(finish, 6000 + text.length * 150 / rate);      // some voices never report the end
    function finish() { clearTimeout(timer); resolve(mine === current); }
    u.onend = u.onerror = finish;
    speechSynthesis.speak(u);
  });
}

let player;
export function playTake(url) {
  hush(); const mine = current;
  return new Promise(resolve => { player = new Audio(url); player.onended = player.onerror = player.onpause = () => resolve(mine === current); player.play().catch(() => resolve(false)); });
}

/* Records one take and recognises it at the same time.
   quiet: stop by itself after this many ms without new words (0: never).  max: longest take in ms.
   done resolves to { text, guesses, seconds, url, problem }, problem being null, 'mic' (no recording at all) or 'service' (recording only). */
export function startTake({ lang = 'en-US', quiet = 2000, max = 20000, onText = () => {}, onStop = () => {}, onLevel = () => {} }) {
  let stopRequested, halted = false;
  const stopped = new Promise(r => { stopRequested = r; });
  const stop = () => { halted = true; stopRequested(); };

  const done = (async () => {
    let stream;
    try { stream = await navigator.mediaDevices.getUserMedia({ audio: true }); } catch { return { text: '', guesses: [], seconds: 0, url: null, problem: 'mic' }; }
    if (halted) { stream.getTracks().forEach(t => t.stop()); return { text: '', guesses: [], seconds: 0, url: null, problem: null }; }

    const chunks = [], recorder = new MediaRecorder(stream);
    recorder.ondataavailable = e => { if (e.data.size) chunks.push(e.data); };
    const recorded = new Promise(r => { recorder.onstop = r; });
    recorder.start();
    const unmeter = meter(stream, onLevel), began = performance.now();

    let problem = canRecognise() ? null : 'service', before = '', now = '', guesses = [], first = 0, last = 0, rec, ended = Promise.resolve();
    const text = () => `${before} ${now}`.trim();
    const listen = () => {
      rec = new (Recogniser())(); Object.assign(rec, { lang, continuous: true, interimResults: true, maxAlternatives: 5 });
      ended = new Promise(resolve => {
        rec.onresult = e => {
          const results = [...e.results].filter(r => r[0]?.transcript.trim());       // the service sends empty results in between
          now = results.map(r => r[0].transcript.trim()).join(' ').trim();
          guesses = results.length === 1 ? [...results[0]].map(a => a.transcript.trim()).filter(Boolean) : [];
          if (now) { last = performance.now(); first ||= last; onText(text()); }
        };
        rec.onspeechstart = () => { first ||= performance.now(); };
        rec.onerror = e => { if (!['no-speech', 'aborted'].includes(e.error)) problem = 'service'; };
        rec.onend = () => {
          resolve();
          if (!halted && !problem) { before = text(); now = ''; setTimeout(() => { if (!halted) listen(); }, 100); }   // the service closes long sessions: carry on
        };
      });
      try { rec.start(); } catch { problem = 'service'; }
    };
    if (!problem) listen();

    const watch = setInterval(() => {
      const t = performance.now();
      if (t - began > max || (!problem && quiet && (last ? t - last > quiet : t - began > 9000))) stop();
    }, 100);
    await stopped;
    clearInterval(watch);
    const end = performance.now(); onStop();
    recorder.stop(); await recorded; unmeter(); stream.getTracks().forEach(t => t.stop());
    if (rec) { try { rec.stop(); } catch { /* already ended */ } await Promise.race([ended, new Promise(r => setTimeout(r, 4000))]); rec.onresult = rec.onend = rec.onerror = null; }
    const heard = text();
    return { text: heard, guesses: before ? [heard] : guesses.length ? guesses : heard ? [heard] : [], seconds: first ? (end - first) / 1000 : 0, url: URL.createObjectURL(new Blob(chunks, { type: recorder.mimeType })), problem };
  })();
  return { stop, done };
}

function meter(stream, onLevel) {
  let ctx; try { ctx = new AudioContext(); } catch { return () => {}; }
  const node = ctx.createAnalyser(), data = new Float32Array(node.fftSize); let frame;
  try { ctx.createMediaStreamSource(stream).connect(node); } catch { ctx.close(); return () => {}; }
  const tick = () => { node.getFloatTimeDomainData(data); onLevel(Math.min(1, Math.sqrt(data.reduce((a, x) => a + x * x, 0) / data.length) * 6)); frame = requestAnimationFrame(tick); };
  tick();
  return () => { cancelAnimationFrame(frame); onLevel(0); ctx.close(); };
}
