import { test, eq, ok } from './harness.mjs';
import { LESSONS, SOUNDS } from '../app/lessons.js';
import { score } from '../app/score.js';
const all = l => [...l.repeat, ...l.role.turns.map(t => t.you)];

test('lessons: 60 in order, unique titles', () => { eq(LESSONS.map(l => l.id), Array.from({ length: 60 }, (_, i) => i + 1)); eq(new Set(LESSONS.map(l => l.title)).size, 60); });
test('lessons: each has a level, and every level has enough to choose from', () => { for (const n of [1, 2, 3]) ok(LESSONS.filter(l => l.level === n).length >= 15, n); ok(LESSONS.every(l => [1, 2, 3].includes(l.level))); });
test('lessons: level 3 has clearly longer lines', () => { const mean = n => { const t = LESSONS.filter(l => l.level === n).flatMap(all); return t.join(' ').split(' ').length / t.length; }; ok(mean(3) > mean(2) + 3, [1, 2, 3].map(mean)); });
test('lessons: complete', () => { for (const l of LESSONS) { eq(l.repeat.length, 6, 'repeat ' + l.id); eq(l.role.turns.length, 4, 'role ' + l.id); ok(l.role.setup && l.role.who, 'setup ' + l.id); for (const t of l.role.turns) ok(t.them && t.you); ok(l.talk.question.endsWith('?') || l.talk.question.endsWith('.'), 'question ' + l.id); eq(l.talk.hints.length, 3); ok(l.talk.sample.split(' ').length >= 30, 'sample ' + l.id); } });
test('lessons: lines are speakable: 4 to 18 words, no digits', () => { for (const l of LESSONS) for (const s of all(l)) { const n = s.split(/\s+/).length; ok(n >= 4 && n <= 18, `${l.id}: ${n} words: ${s}`); ok(!/\d/.test(s), s); } });
test('lessons: no sentence is used twice', () => { const a = LESSONS.flatMap(all); eq(a.filter((s, i) => a.indexOf(s) !== i), []); });
test('lessons: every line scores 100 against itself', () => { for (const s of [...LESSONS.flatMap(all), ...Object.values(SOUNDS).flatMap(x => x.phrases)]) eq(score(s, s).pct, 100, s); });
test('sounds: 15, once in every 15 lessons', () => { eq(Object.keys(SOUNDS).length, 15); for (const id of Object.keys(SOUNDS)) { const u = LESSONS.filter(l => l.sound === id).map(l => l.id); eq(u.map(x => x - u[0]), [0, 15, 30, 45], id); } });
test('sounds: complete, and paired words can be told apart', () => { for (const [id, s] of Object.entries(SOUNDS)) { ok(s.name && s.tip && s.vi, id); eq(s.pairs.length, 12, id); eq(s.phrases.length, 3, id); eq(new Set(s.pairs.flat()).size, s.pairs.flat().length, id); for (const [a, b] of s.pairs) ok(score(a, b).pct === 0 || s.stress, `${id}: ${a}/${b} sound the same to the scorer`); } });
