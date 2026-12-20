import { test, eq, ok } from './harness.mjs';
import { dateKey, addDays, recordWord, dueWords, reviewWords, streak, pickLesson, sessionItems, finishSession, levelLesson, newState } from '../app/schedule.js';
const D = '2026-12-13';
const lessons = Array.from({ length: 30 }, (_, i) => ({ id: i + 1, sound: 's', repeat: ['Check the w' + (i + 1)], role: { turns: [{ them: 'Hi', you: 'Hello' }] }, talk: { question: 'Why?' } }));

test('dates: local day and month ends', () => { eq(dateKey(new Date(2026, 11, 3, 23, 59)), '2026-12-03'); eq(addDays('2026-12-31', 1), '2027-01-01'); eq(addDays('2026-03-01', -1), '2026-02-28'); });
test('weak: a miss is due tomorrow, not today', () => { const s = newState(); recordWord(s, 'sensor', false, D); eq(dueWords(s, D), []); eq(dueWords(s, addDays(D, 1)), ['sensor']); });
test('weak: a good word is never added', () => { const s = newState(); recordWord(s, 'sensor', true, D); eq(s.weak, {}); });
test('weak: function words are never added', () => { const s = newState(); recordWord(s, 'the', false, D); eq(s.weak, {}); });
test('weak: a small word that was drilled on its own comes back, and can be mastered', () => {
  const s = newState(), drilled = (ok, d) => recordWord(s, 'they', ok, d, 1, true); let d = D; drilled(false, d); eq(dueWords(s, addDays(d, 1)), ['they']); recordWord(s, 'they', false, addDays(d, 1)); eq(s.weak.they.misses, 1, 'in a sentence it doesn’t count');
  for (const n of [1, 2, 5]) { d = addDays(d, n); drilled(true, d); } eq(s.weak, {}); eq(s.mastered, ['they']);
});
test('weak: a retry on the same day does not clear it', () => { const s = newState(); recordWord(s, 'sensor', false, D); recordWord(s, 'sensor', true, D); eq(dueWords(s, addDays(D, 1)), ['sensor']); });
test('weak: returns after 2, then 5 days, then is mastered', () => {
  const s = newState(); let d = D; recordWord(s, 'sensor', false, d);
  d = addDays(d, 1); recordWord(s, 'sensor', true, d); eq(s.weak.sensor.due, addDays(d, 2));
  d = addDays(d, 2); recordWord(s, 'sensor', true, d); eq(s.weak.sensor.due, addDays(d, 5));
  d = addDays(d, 5); recordWord(s, 'sensor', true, d); eq(s.weak, {}); eq(s.mastered, ['sensor']);
});
test('weak: a miss starts again and leaves the mastered list', () => { const s = newState(); s.mastered = ['sensor']; recordWord(s, 'sensor', false, D); eq(s.weak.sensor.box, 0); eq(s.mastered, []); });
test('weak: a word named like an object property is safe', () => { const s = newState(); recordWord(s, 'constructor', true, D); eq(Object.keys(s.weak), []); recordWord(s, 'constructor', false, D); eq(Object.keys(s.weak), ['constructor']); });
test('review: due words first, then today, at most 8', () => {
  const s = newState(); for (const w of ['alpha', 'beta']) recordWord(s, w, false, addDays(D, -3));
  for (let i = 0; i < 9; i++) recordWord(s, 'today' + i, false, D);
  const r = reviewWords(s, D); eq(r.length, 8); eq(r.slice(0, 2).sort(), ['alpha', 'beta']); ok(r[2].startsWith('today'));
});
test('streak: today, yesterday, gap, repeated days', () => {
  const h = (...ds) => ds.map(date => ({ date, lesson: 1 }));
  eq(streak([], D), 0); eq(streak(h(D), D), 1); eq(streak(h(addDays(D, -2), addDays(D, -1)), D), 2);
  eq(streak(h(addDays(D, -2)), D), 0); eq(streak(h(addDays(D, -1), D, D), D), 2);
});
test('lesson: in order, skipping those done', () => { const s = newState(); eq(pickLesson(s, lessons).id, 1); s.history = [{ date: D, lesson: 1 }, { date: D, lesson: 3 }]; eq(pickLesson(s, lessons).id, 2); });
test('levels: the next new lesson of the chosen level, then of the one above, then repeats', () => {
  const ls = Array.from({ length: 20 }, (_, i) => ({ ...lessons[i], level: i % 2 + 1 })), s = newState(), next = level => levelLesson(s, ls, level).id, finish = id => s.history.push({ date: '2026-01-01', lesson: id, score: 90, wpm: null, secs: 1 });
  eq([next(1), next(2), next(undefined)], [1, 2, 1]); finish(1); eq([next(1), next(2)], [3, 2]);
  for (let i = 3; i < 20; i += 2) finish(i); eq(next(1), 2, 'level 1 is done: on to level 2');
  for (let i = 2; i <= 20; i += 2) finish(i); eq(next(1) % 2, 1, 'all done: repeat within the level'); eq(next(2) % 2, 0);
});
test('lesson: after all 30, the one with most weak words, not recent', () => {
  const s = newState(); s.history = lessons.map(l => ({ date: D, lesson: l.id }));
  eq(pickLesson(s, lessons).id, 1);
  recordWord(s, 'w12', false, D); recordWord(s, 'w29', false, D); eq(pickLesson(s, lessons).id, 12);
});
test('items: warm-up takes one of three sets', () => {
  const sound = { pairs: ['a b', 'c d', 'e f', 'g h', 'i j', 'k l', 'm n', 'o p', 'q r', 's t', 'u v', 'w x'].map(x => x.split(' ')), phrases: ['one', 'two', 'three'] };
  const a = sessionItems(lessons[0], sound, 0, []), b = sessionItems(lessons[15], sound, 1, ['sensor']), c = sessionItems(lessons[29], sound, 2, []);
  eq(a.slice(0, 3).map(i => i.text), ['a', 'b', 'c']); eq(a[1].not, 'a'); eq(a[8].text, 'one');
  eq(b[0].text, 'i'); eq(b[8].text, 'two'); eq(c.slice(0, 9).map(i => i.text), ['q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'three']); eq(a.map(i => i.step).filter((x, i, l) => l.indexOf(x) === i), ['warm', 'repeat', 'role', 'talk']); eq(b.at(-1), { step: 'review', kind: 'word', text: 'sensor' });
});
test('finish: counts with 5 attempts, averages scored items', () => {
  const s = newState(); s.current = { date: D, lesson: 4, results: { 0: 100, 1: 50, 2: null, 3: null, 4: 90 }, wpm: 110, secs: 700 };
  eq(finishSession(s), { counted: true, score: 80 }); eq(s.history, [{ date: D, lesson: 4, score: 80, wpm: 110, secs: 700 }]); eq(s.current, null);
});
test('finish: too few attempts are not counted', () => { const s = newState(); s.current = { date: D, lesson: 4, results: { 0: 100 }, wpm: null, secs: 9 }; eq(finishSession(s).counted, false); eq(s.history, []); });
test('finish: only self-rated gives no score', () => { const s = newState(); s.current = { date: D, lesson: 1, results: { 0: null, 1: null, 2: null, 3: null, 4: null }, wpm: null, secs: 9 }; eq(finishSession(s), { counted: true, score: null }); });
test('session: a lesson with recall has Say-it steps instead of the talk', () => {
  const sound = { pairs: ['a b', 'c d', 'e f', 'g h', 'i j', 'k l', 'm n', 'o p'].map(x => x.split(' ')), phrases: ['one', 'two'] };
  const l = { ...lessons[0], repeat: ['a b c', 'd e f', 'g h i', 'j k l'], recall: [0, 2], talk: undefined }, it = sessionItems(l, sound, 0, []);
  eq(it.filter(x => x.step === 'say').map(x => [x.text, x.hide]), [['a b c', true], ['g h i', true]]); eq(it.some(x => x.step === 'talk'), false);
  ok(sessionItems(lessons[0], sound, 0, []).some(x => x.step === 'talk') && !sessionItems(lessons[0], sound, 0, []).some(x => x.step === 'say'));
});
test('session: a grammar step after Repeat, its sentences hidden behind a cue; none for a session begun without it', () => {
  const sound = { pairs: ['a b', 'c d', 'e f', 'g h'].map(x => x.split(' ')), phrases: ['one'] };
  const grammar = { drills: [{ cue: 'x', text: 'Say x.' }, { cue: 'y', text: 'Say y.' }] }, l = { ...lessons[0], grammar }, it = sessionItems(l, sound, 0, []);
  eq(it.filter(x => x.step === 'grammar').map(x => [x.text, x.cue, x.hide]), [['Say x.', 'x', true], ['Say y.', 'y', true]]);
  eq([...new Set(it.map(x => x.step))].slice(0, 4), ['warm', 'repeat', 'grammar', 'role']);
  eq(sessionItems(l, sound, 0, [], false).some(x => x.step === 'grammar'), false); eq(sessionItems(lessons[0], sound, 0, []).some(x => x.step === 'grammar'), false);
});
