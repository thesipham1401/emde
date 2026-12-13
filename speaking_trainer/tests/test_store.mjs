import { test, eq, ok } from './harness.mjs';
import { load, save, parseBackup } from '../app/store.js';
import { newState, recordWord } from '../app/schedule.js';
const box = (init = {}) => ({ d: init, getItem(k) { return this.d[k] ?? null; }, setItem(k, v) { this.d[k] = v; } });

test('store: first run, then round trip', () => { const b = box(); eq(load(b), newState()); const s = newState(); recordWord(s, 'sensor', false, '2026-12-13'); save(s, b); eq(load(b), s); });
test('store: damaged data is kept aside, not lost', () => { const b = box({ 'speaking-trainer': '{oops' }); eq(load(b), newState()); eq(b.d['speaking-trainer-damaged'], '{oops'); });
test('store: backup is checked before use', () => {
  const good = { ...newState(), history: [{ date: '2026-12-13', lesson: 2, score: 80, wpm: null, secs: 5 }] };
  eq(parseBackup(JSON.stringify(good)), good);
  for (const bad of ['no', '[]', '{}', '{"v":1,"history":[{"date":"x","lesson":1}],"weak":{}}', '{"v":1,"history":[],"weak":{"a":1}}', '{"v":1,"history":[{"date":"2026-12-13","lesson":99}],"weak":{}}', '{"v":1,"history":[],"weak":{},"mastered":5}']) { let e; try { parseBackup(bad); } catch (x) { e = x; } ok(e, 'accepted: ' + bad); }
});
test('store: a full or blocked store reports failure', () => { eq(save(newState(), { setItem() { throw new Error('full'); } }), false); eq(save(newState(), box()), true); });
