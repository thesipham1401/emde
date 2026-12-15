// Scores every sound of a recording with Azure's pronunciation assessment, using the learner's own key.
import { phone } from './phones.js';
import { score as compare } from './score.js';

const STORE = 'speaking-trainer-azure';          // the key is kept apart from the progress, so it is never in a backup or in the gist
const RATE = 16000;

const PROBLEMS = {
  off: 'Sound scoring isn’t set up on this device.',
  key: 'This doesn’t look like a key. Copy KEY 1 from Azure again: it has only letters and digits.',
  region: 'Enter the region as Azure shows it, for example southeastasia.',
  auth: 'Azure didn’t accept this key. Check that the key and the region belong to the same resource.',
  offline: 'Azure can’t be reached. Check your internet and, in Settings, the region.',
  quota: 'Azure refused the request. The free hours of this month may be used up, or the key may not allow speech.',
  busy: 'Azure is busy, or the free hours of this month are used up. Wait a moment and try again.',
  service: 'Azure had a problem. Try again in a moment.',
  empty: 'Azure sent no scores for this recording. Try again.',
  silence: 'Azure heard no speech in this recording.',
  sound: 'This recording can’t be read by the app.',
};
const problem = kind => ({ problem: { kind, text: PROBLEMS[kind] } });

// Samples from -1 to 1 as a WAV file: 16 bits, one channel.
export function encodeWav(samples) {
  const bytes = new Uint8Array(44 + samples.length * 2), v = new DataView(bytes.buffer), name = (at, s) => { for (let i = 0; i < 4; i++) bytes[at + i] = s.charCodeAt(i); };
  name(0, 'RIFF'); v.setUint32(4, 36 + samples.length * 2, true); name(8, 'WAVE'); name(12, 'fmt '); v.setUint32(16, 16, true); v.setUint16(20, 1, true); v.setUint16(22, 1, true);
  v.setUint32(24, RATE, true); v.setUint32(28, RATE * 2, true); v.setUint16(32, 2, true); v.setUint16(34, 16, true); name(36, 'data'); v.setUint32(40, samples.length * 2, true);
  samples.forEach((x, i) => v.setInt16(44 + i * 2, Math.round(Math.max(-1, Math.min(1, x)) * 32767), true));
  return bytes;
}
// The recorder's own format (it differs between browsers) as WAV.
export async function toWav(url) {
  const sound = await new OfflineAudioContext(1, 1, RATE).decodeAudioData(await (await fetch(url)).arrayBuffer());      // decoding also changes the rate
  const mix = new Float32Array(sound.length);
  for (let c = 0; c < sound.numberOfChannels; c++) sound.getChannelData(c).forEach((x, i) => { mix[i] += x / sound.numberOfChannels; });
  return encodeWav(mix);
}

const scores = x => x?.PronunciationAssessment ?? x ?? {};            // the two versions of the service nest them differently
const grade = n => n >= 80 ? 'good' : n >= 60 ? 'mid' : 'bad';
export function readResult(data) {
  if (['InitialSilenceTimeout', 'NoMatch', 'BabbleTimeout'].includes(data?.RecognitionStatus)) return problem('silence');
  const best = data?.NBest?.[0], words = (best?.Words ?? []).filter(w => scores(w).ErrorType !== 'Insertion').map(w => ({
    text: w.Word, missed: scores(w).ErrorType === 'Omission', clear: scores(w).ErrorType !== 'Omission' && scores(w).AccuracyScore >= 60,      // 60 is also Azure's limit
    sounds: (w.Phonemes ?? []).filter(p => p.Phoneme).map(p => {
      const { ipa } = phone(p.Phoneme);
      if (!Number.isFinite(scores(p).AccuracyScore)) return { ipa, score: null, level: 'none', heard: null };
      const score = Math.round(scores(p).AccuracyScore), level = grade(score), top = scores(p).NBestPhonemes?.[0]?.Phoneme, heard = top ? phone(top).ipa : ipa;
      return { ipa, score, level, heard: level === 'good' || heard === ipa ? null : heard };
    }),
  }));
  if (!words.some(w => w.missed || w.sounds.some(s => s.score !== null))) return problem('empty');
  return { problem: null, score: Number.isFinite(scores(best).AccuracyScore) ? Math.round(scores(best).AccuracyScore) : null, words };
}
// Where the weakest sound is: [word, sound], or null if all are good.
export function worst({ words }) {
  let found = null, low = 80;
  words.forEach((w, i) => { if (!w.missed) w.sounds.forEach((s, j) => { if (s.score !== null && s.score < low) { low = s.score; found = [i, j]; } }); });
  return found;
}

// The same per-word result as score() gives for recognised text, for browsers without a recogniser.
export function wordsFrom(text, { words }) {
  const said = list => compare(text, list.map(w => w.text).join(' ')), clear = said(words.filter(w => w.clear)), spoken = said(words.filter(w => !w.missed));
  return { pct: clear.pct, words: clear.words.map((w, i) => ({ text: w.text, status: w.status === 'ok' ? 'ok' : spoken.words[i].status === 'ok' ? 'wrong' : 'missed' })) };
}

const goodKey = k => typeof k === 'string' && /^[A-Za-z0-9]{32,200}$/.test(k), goodRegion = r => typeof r === 'string' && /^[a-z0-9]{3,40}$/.test(r);      // the region becomes part of the address: letters and digits only

export function createAssess({ storage = localStorage, fetch: send = (...a) => fetch(...a), onStatus = () => {} } = {}) {
  let account = null, trouble = null, busy = false;
  try { const a = JSON.parse(storage.getItem(STORE)); if (goodKey(a?.key) && goodRegion(a?.region)) account = { key: a.key, region: a.region }; } catch { /* not set up */ }

  async function ask({ key, region }, text, wav) {
    let sound; try { sound = await wav; } catch { return problem('sound'); }
    const wanted = { ReferenceText: text.replace(/[‘’]/g, "'"), GradingSystem: 'HundredMark', Granularity: 'Phoneme', Dimension: 'Comprehensive', EnableMiscue: 'True', PhonemeAlphabet: 'IPA', NBestPhonemeCount: 5 };
    try {
      const r = await send(`https://${region}.stt.speech.microsoft.com/speech/recognition/conversation/cognitiveservices/v1?language=en-US&format=detailed`, {
        method: 'POST', body: sound, signal: AbortSignal.timeout(20000),
        headers: { 'Ocp-Apim-Subscription-Key': key, 'Content-Type': 'audio/wav; codecs=audio/pcm; samplerate=16000', Accept: 'application/json', 'Pronunciation-Assessment': btoa(String.fromCharCode(...new TextEncoder().encode(JSON.stringify(wanted)))) },
      });
      if (!r.ok) return problem({ 401: 'auth', 403: 'quota', 429: 'busy' }[r.status] ?? 'service');
      return readResult(await r.json().catch(() => null));
    } catch { return problem('offline'); }
  }

  return {
    status: () => ({ connected: Boolean(account), region: account?.region ?? null, busy, problem: trouble }),
    // Tries the key with half a second of silence before keeping it.
    async connect(key, region) {
      const typed = { key: key.trim(), region: region.toLowerCase().replace(/\s+/g, '') };
      trouble = !goodKey(typed.key) ? problem('key').problem : !goodRegion(typed.region) ? problem('region').problem : null;
      if (!trouble) {
        busy = true; onStatus();
        const r = await ask(typed, 'hello', encodeWav(new Float32Array(RATE / 2)));
        busy = false;
        if (r.problem && !['silence', 'empty'].includes(r.problem.kind)) trouble = r.problem;
        else { account = typed; try { storage.setItem(STORE, JSON.stringify(typed)); } catch { /* works until the page is closed */ } }
      }
      onStatus();
    },
    disconnect() { account = trouble = null; try { storage.removeItem(STORE); } catch { /* nothing was kept */ } onStatus(); },
    // text: what should have been said. wav: the sound, or a promise of it.
    check: async (text, wav) => account ? ask(account, text, wav) : problem('off'),
  };
}
