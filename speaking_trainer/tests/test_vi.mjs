import { test, eq, ok } from './harness.mjs';
import { meaning, VI, VI_LESSONS, VI_PHRASES, VI_WORDS } from '../app/vi.js';
import { LESSONS, PACKS, SOUNDS } from '../app/lessons.js';
import { cleanWord } from '../app/score.js';
const marks = s => /[àáảãạăằắẳẵặâầấẩẫậđèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵ]/i.test(s);

test('meaning: every text of every lesson', () => { eq(VI_LESSONS.length, 60); VI_LESSONS.forEach((v, i) => { eq(v.lines, 19, 'lesson ' + (i + 1)); for (const s of [...v.repeat, ...v.turns.flatMap(t => [t.them, t.you]), v.question, ...v.hints, v.sample]) ok(s && marks(s), `lesson ${i + 1}: ${s}`); }); });
test('meaning: questions stay questions, so the lines are in step', () => {
  LESSONS.forEach((l, i) => { const v = VI_LESSONS[i], q = s => /\?/.test(s);
    [...l.repeat.map((s, n) => [s, v.repeat[n]]), ...l.role.turns.flatMap((t, n) => [[t.them, v.turns[n].them], [t.you, v.turns[n].you]]), [l.talk.question, v.question]].forEach(([en, vi]) => eq(q(vi), q(en), `lesson ${l.id}: ${en} / ${vi}`));
    eq(v.sample.split(/[.?] /).length, l.talk.sample.split(/[.?] /).length, `sample ${l.id}`); });
});
test('meaning: all three phrases of every sound', () => { for (const id of Object.keys(SOUNDS)) { eq(VI_PHRASES[id]?.length, 3, id); for (const s of VI_PHRASES[id]) ok(marks(s), s); } });
export const lessonWords = () => {
  const texts = [...LESSONS.flatMap(l => [...l.repeat, l.role.setup, ...l.role.turns.flatMap(t => [t.them, t.you]), l.talk.question, ...l.talk.hints, l.talk.sample]), ...Object.values(SOUNDS).flatMap(s => [...s.phrases, ...s.pairs.flatMap(p => s.stress ? [p[0]] : p)])];
  texts.push(...LESSONS.flatMap(l => [l.grammar.model, ...l.grammar.drills].map(d => d.text)));
  return new Set(texts.flatMap(t => t.split(/\s+/)).map(cleanWord).filter(Boolean));
};
test('meaning: the two words of a pair never look the same, in both courses', () => {
  for (const [course, { sounds }] of Object.entries(PACKS)) for (const s of Object.values(sounds)) if (!s.stress) for (const [a, b] of s.pairs) ok(VI[course].meaning(a) !== VI[course].meaning(b), `${course}: ${a} / ${b}: ${VI[course].meaning(a)}`);
});
test('meaning: no computer words in the clinic course', () => { for (const w of ['thread', 'park', 'flash', 'driver', 'building', 'path', 'track', 'fill', 'lean', 'file']) ok(VI.dental.words.get(w) !== VI.work.words.get(w), w); });
test('meaning: every single word in the lessons', () => eq([...lessonWords()].filter(w => !VI_WORDS.get(w)), []));
test('meaning: found by the English text', () => {
  for (const l of LESSONS) for (const s of [...l.repeat, l.role.setup, ...l.role.turns.flatMap(t => [t.them, t.you]), l.talk.question, ...l.talk.hints, l.talk.sample]) ok(marks(meaning(s) ?? ''), s);
  eq(meaning(SOUNDS.thin.phrases[1]), VI_PHRASES.thin[1]);
  eq(meaning('Firmware'), VI_WORDS.get('firmware')); eq(meaning('qqq'), undefined);
  eq(meaning(LESSONS[2].role.setup), 'Bạn nhờ một kỹ sư kỳ cựu giúp đỡ.');
});
