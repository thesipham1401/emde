import { test, eq, ok } from './harness.mjs';
import { createAssess, encodeWav, readResult, wordsFrom, worst } from '../app/assess.js';
import { phone } from '../app/phones.js';
import { IPA } from '../app/ipa-data.js';
import { SHAPES } from '../app/mouth.js';
import { fakeAzure } from './fake_azure.js';

const KEY = 'a'.repeat(32), WAV = encodeWav(new Float32Array(1600));
const memory = (start = {}) => { const m = { ...start }; return { m, getItem: k => m[k] ?? null, setItem: (k, v) => { m[k] = v; }, removeItem: k => { delete m[k]; } }; };
const setup = async (connected = true) => { const az = fakeAzure(), storage = memory(), a = createAssess({ storage, fetch: az.fetch }); if (connected) await a.connect(KEY, 'southeastasia'); az.log.length = 0; return { az, storage, a }; };

test('phones: Azure’s spellings become the ones used in the app', () => {
  eq(['ɹ', 'ɛ', 'ɝ', 'ɚ', 'i', 'u', 'ɑ', 'g'].map(p => phone(p).ipa), ['r', 'e', 'ɜːr', 'ər', 'iː', 'uː', 'ɑː', 'ɡ']);
  eq(['th', 'dh', 'ih', 'iy', 'ae', 'r', 'sh', 'ch', 'jh', 'ng', 'ax', 'y', 'h', 'hh'].map(p => phone(p).ipa), ['θ', 'ð', 'ɪ', 'iː', 'æ', 'r', 'ʃ', 'tʃ', 'dʒ', 'ŋ', 'ə', 'j', 'h', 'h']);
  eq(phone('t͡ʃ').ipa, 'tʃ'); eq(phone('ˈɪ').ipa, 'ɪ'); eq(phone('??').ipa, '??');
});
test('phones: every sound of the lessons has an example and a tip in both languages', () => {
  const all = new Set(Object.values(IPA).flatMap(v => v.match(/tʃ|dʒ|[aeo][ɪʊ]|ɔɪ|[^ˈˌ\s]ː?/gu)));
  for (const p of all) { const s = phone(p); ok(s.en && s.vi && s.word, p); }
  for (const [k, s] of Object.entries(SHAPES)) eq(phone(s.ipa).shape, k);
});

test('assess: a WAV file of 16 kHz, 16 bits, one channel', () => {
  const b = new DataView(encodeWav(Float32Array.of(0, 1, -1, 2)).buffer), name = at => String.fromCharCode(...[0, 1, 2, 3].map(i => b.getUint8(at + i)));
  eq([name(0), name(8), name(12), name(36)], ['RIFF', 'WAVE', 'fmt ', 'data']);
  eq([b.getUint32(4, true), b.getUint16(20, true), b.getUint16(22, true), b.getUint32(24, true), b.getUint32(28, true), b.getUint16(32, true), b.getUint16(34, true), b.getUint32(40, true)], [44, 1, 1, 16000, 32000, 2, 16, 8]);
  eq([0, 1, 2, 3].map(i => b.getInt16(44 + i * 2, true)), [0, 32767, -32767, 32767]);
});
test('assess: off until a key is entered; nothing is sent', async () => {
  const { az, a } = await setup(false); eq(a.status().connected, false); eq((await a.check('card', WAV)).problem.kind, 'off'); eq(az.log.length, 0);
});
test('assess: connecting tries the key with silence and keeps it apart from the progress', async () => {
  const az = fakeAzure(), storage = memory(), a = createAssess({ storage, fetch: az.fetch });
  await a.connect(` ${KEY} `, 'Southeast Asia'); eq(a.status().connected, true); eq(a.status().problem, null); eq(a.status().region, 'southeastasia'); eq(az.log.length, 1);
  eq(Object.keys(storage.m), ['speaking-trainer-azure']); eq(createAssess({ storage, fetch: az.fetch }).status().connected, true);
  ok(!JSON.stringify(a.status()).includes(KEY)); a.disconnect(); eq(a.status().connected, false); eq(storage.m, {});
});
test('assess: mistakes while connecting are explained and nothing is kept', async () => {
  for (const [key, region, kind, calls] of [['b'.repeat(32), 'southeastasia', 'auth', 1], [KEY, 'nowhere', 'offline', 0], ['short', 'southeastasia', 'key', 0], [KEY, 'evil.com/?x=', 'region', 0], [KEY, '', 'region', 0]]) {
    const { az, storage, a } = await setup(false); await a.connect(key, region); eq([a.status().connected, a.status().problem.kind, az.log.length], [false, kind, calls], region + key[0]); ok(a.status().problem.text); eq(storage.m, {});
  }
});
test('assess: damaged or blocked storage means not connected', () => {
  for (const v of ['{', 'null', '{"key":1,"region":"x"}', JSON.stringify({ key: KEY, region: 'evil.com/' })]) eq(createAssess({ storage: memory({ 'speaking-trainer-azure': v }) }).status().connected, false, v);
  eq(createAssess({ storage: { getItem() { throw new Error('blocked'); } } }).status().connected, false);
});
test('assess: asks for each sound of the text', async () => {
  const { az, a } = await setup(); await a.check('I’ve a card – now', WAV);
  const { url, ask, type, start } = az.log[0]; ok(/language=en-US/.test(url) && /format=detailed/.test(url)); eq(type, 'audio/wav; codecs=audio/pcm; samplerate=16000'); eq(start, 'RIFF');
  eq([ask.ReferenceText, ask.Granularity, ask.GradingSystem, ask.Dimension, ask.PhonemeAlphabet], ["I've a card – now", 'Phoneme', 'HundredMark', 'Comprehensive', 'IPA']);
});
test('assess: scores, levels and what a weak sound resembled; in both shapes of the answer', async () => {
  for (const flat of [false, true]) {
    const { az, a } = await setup(); az.flat = flat; az.weak = { card: { 0: [70, 'k'], 3: [20, 't'] } }; az.missed = ['my'];
    const r = await a.check('my card', WAV); eq(r.problem, null); eq(r.score, 88); eq(r.words.map(w => [w.text, w.missed]), [['my', true], ['card', false]]);      // the extra "um" is left out
    eq(r.words[1].sounds.map(s => [s.ipa, s.score, s.level, s.heard]), [['k', 70, 'mid', null], ['ɑː', 95, 'good', null], ['r', 95, 'good', null], ['d', 20, 'bad', 't']]);
  }
});
test('assess: the weakest sound comes first, good ones are left alone', async () => {
  const { az, a } = await setup(); az.weak = { card: { 0: [70, 'k'], 3: [20, 't'] } };
  const r = await a.check('card', WAV); eq(worst(r), [0, 3]); az.weak = {}; eq(worst(await a.check('card', WAV)), null);
});
test('assess: each failure has its own explanation', async () => {
  for (const [set, kind] of [[{ silent: true }, 'silence'], [{ offline: true }, 'offline'], [{ status: 401 }, 'auth'], [{ status: 403 }, 'quota'], [{ status: 429 }, 'busy'], [{ status: 500 }, 'service'], [{ status: 400 }, 'service']]) {
    const { az, a } = await setup(); Object.assign(az, set); const r = await a.check('card', WAV); eq(r.problem?.kind, kind); ok(r.problem.text.length > 10); eq(a.status().connected, true);
  }
  const { a } = await setup(); eq((await a.check('card', Promise.reject(new Error('undecodable')))).problem.kind, 'sound');
});
test('assess: an answer without scores is a problem, not a perfect result', () => {
  for (const x of [null, {}, { RecognitionStatus: 'Success' }, { RecognitionStatus: 'Success', NBest: [] }, { RecognitionStatus: 'Success', NBest: [{ Words: [{ Word: 'card' }] }] }]) eq(readResult(x).problem.kind, 'empty', JSON.stringify(x));
});
test('assess: a good key is kept when silence gets an answer without scores', async () => {
  const a = createAssess({ storage: memory(), fetch: async () => new Response('{"RecognitionStatus":"Success","NBest":[]}') }); await a.connect(KEY, 'southeastasia'); eq(a.status().connected, true); eq(a.status().problem, null);
});
test('assess: words can be judged without the browser’s recogniser', () => {
  const word = (text, AccuracyScore, ErrorType = 'None') => ({ Word: text, AccuracyScore, ErrorType, Phonemes: ErrorType === 'Omission' ? [] : [{ Phoneme: 't', AccuracyScore }] });
  const read = Words => readResult({ RecognitionStatus: 'Success', NBest: [{ Words }] });
  const r = wordsFrom('Hi, the follow-up works.', read([word('hi', 90), word('the', 0, 'Omission'), word('follow', 90), word('up', 80), word('works', 40, 'Mispronunciation')]));
  eq(r.words, [{ text: 'Hi,', status: 'ok' }, { text: 'the', status: 'missed' }, { text: 'follow-up', status: 'ok' }, { text: 'works.', status: 'wrong' }]); eq(r.pct, 50);
  eq(wordsFrom('card', read([word('card', 60)])).pct, 100); eq(wordsFrom('card', read([word('card', 59)])), { pct: 0, words: [{ text: 'card', status: 'wrong' }] });
});
test('assess: a sound without a score is shown, not hidden', () => {
  const r = readResult({ RecognitionStatus: 'Success', NBest: [{ Words: [{ Word: 'car', AccuracyScore: 90, Phonemes: [{ Phoneme: 'k', AccuracyScore: 90 }, { Phoneme: 'ɹ' }] }] }] });
  eq(r.words[0].sounds.map(s => [s.ipa, s.score, s.level]), [['k', 90, 'good'], ['r', null, 'none']]); eq(worst(r), null);
});
