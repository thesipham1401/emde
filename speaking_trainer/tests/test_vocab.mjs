import { test, eq, ok } from './harness.mjs';
import { LEARNED, VOCABULARY, gap, judgeRecall, recordRecall, round, vocabStats } from '../app/vocab.js';
import { addDays, newState } from '../app/schedule.js';
import { merge, shared } from '../app/sync.js';
import { parseBackup } from '../app/store.js';
import { meaning } from '../app/vi.js';
import { cleanWord, isFunctionWord } from '../app/score.js';
const D = '2026-12-13', done = (...ids) => ({ ...newState(), history: ids.map(lesson => ({ date: D, lesson, score: 80, wpm: 100, secs: 600 })) });

test('vocabulary: content words with a meaning and a sentence, each once', () => {
  ok(VOCABULARY.length > 300, VOCABULARY.length); eq(new Set(VOCABULARY.map(x => x.word)).size, VOCABULARY.length);
  for (const x of VOCABULARY) ok(meaning(x.word) && !isFunctionWord(x.word) && x.text.split(/\s+/).map(cleanWord).includes(x.word), x.word);
  ok(!(VOCABULARY.some(x => x.word === 'sensor') && VOCABULARY.some(x => x.word === 'sensors')), 'one form of a word is enough');
});
test('vocabulary: the sentence hides the word, not the rest', () => { eq(gap('Hi, I just joined the firmware team.', 'firmware'), ['Hi, I just joined the ', null, ' team.']); eq(gap('Test it, then test.', 'test'), ['', null, ' it, then ', null, '.']); });
test('vocabulary round: new words come from the lessons already done', () => {
  eq(new Set(round(done(3), D).map(x => x.lesson)), new Set([3])); ok(round(done(3), D).every(x => x.lesson === 3)); eq(round(done(3), D).length, 10);
  ok(round(newState(), D).every(x => x.lesson === 1), 'before the first session: lesson 1');
});
test('vocabulary round: words that are due come first, longest waiting first', () => {
  const s = done(1), [a, b, c] = VOCABULARY.filter(x => x.lesson === 1).map(x => x.word);
  recordRecall(s, a, false, addDays(D, -1)); recordRecall(s, b, false, addDays(D, -3)); recordRecall(s, c, true, D);
  const r = round(s, D).map(x => x.word); eq(r.slice(0, 2), [b, a]); ok(!r.includes(c));
});
test('vocabulary: a known word comes back later and later, a forgotten one tomorrow', () => {
  const s = newState(); let d = D; const waits = [];
  for (let i = 0; i < 7; i++) { recordRecall(s, 'sensor', true, d); waits.push([1, 3, 7, 16, 35, 90].find(n => addDays(d, n) === s.vocab.sensor.due)); d = s.vocab.sensor.due; }
  eq(waits, [3, 7, 16, 35, 90, 90, 90]); recordRecall(s, 'sensor', false, d); eq([s.vocab.sensor.box, s.vocab.sensor.due], [0, addDays(d, 1)]);
  recordRecall(s, 'sensor', true, d); eq(s.vocab.sensor.box, 0, 'right again on the same day changes nothing');
});
test('vocabulary: counts', () => { const s = done(1); recordRecall(s, 'firmware', false, D); s.vocab.team = { box: LEARNED, due: D, misses: 0, last: D, at: 1 }; const v = vocabStats(s, D); eq([v.due, v.learning, v.learned], [1, 1, 1]); ok(v.fresh > 5); });
test('vocabulary: right when any guess has the word, also inside a sentence', () => {
  eq(judgeRecall('sensor', ['censor', 'sensor']).status, 'ok'); eq(judgeRecall('sensor', ['the sensor']).status, 'ok'); eq(judgeRecall('sensor', ['center']).status, 'other'); eq(judgeRecall('big', ['large']).status, 'same'); eq(judgeRecall('sensor', []).status, 'none'); eq(judgeRecall('big', ['pig', 'large']).heard, 'large');
});
test('vocabulary: both devices’ words are merged, the latest answer counts', () => {
  const a = newState(), b = newState(); recordRecall(a, 'sensor', true, D, 10); recordRecall(b, 'sensor', false, D, 20); recordRecall(b, 'board', true, D, 5);
  const m = merge(a, b); eq(m.vocab.sensor.box, 0); eq(Object.keys(shared(m).vocab), ['board', 'sensor']); eq(shared(merge(a, b)), shared(merge(b, a))); eq(shared(merge(m, b)), shared(m));
});
test('vocabulary: in backups; old backups and devices without it still work', () => {
  const s = newState(); recordRecall(s, 'sensor', true, D); eq(parseBackup(JSON.stringify(s)).vocab, s.vocab);
  const old = newState(); delete old.vocab; eq(parseBackup(JSON.stringify(old)).vocab, {}); eq(merge(s, old).vocab, s.vocab);
  let refused = false; try { parseBackup(JSON.stringify({ ...s, vocab: { x: { box: 'a' } } })); } catch { refused = true; } ok(refused);
});
