import { test, eq, ok } from './harness.mjs';
import { PACKS } from '../app/lessons.js';
import { VI } from '../app/vi.js';
import { score, cleanWord } from '../app/score.js';
import { shapesFor, SHAPES } from '../app/mouth.js';
const { lessons: LESSONS, sounds: SOUNDS, levels: LEVELS } = PACKS.dental, V = VI.dental;
const COUNT = 37;
const levelOf = id => id <= 15 ? 1 : id <= 30 ? 2 : 3;
const lines = l => [...l.repeat, ...l.role.turns.map(t => t.you)];
const texts = l => [...l.repeat, l.role.setup, ...l.role.turns.flatMap(t => [t.them, t.you]), ...l.talk ? [l.talk.question, ...l.talk.hints, l.talk.sample] : []];
const marks = s => /[àáảãạăằắẳẵặâầấẩẫậđèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵ]/i.test(s);

test('dental: lessons in order, unique titles, levels 1, 2 and 3', () => {
  eq(LESSONS.length, COUNT); eq(LESSONS.map(l => l.id), LESSONS.map((_, i) => i + 1)); eq(new Set(LESSONS.map(l => l.title)).size, LESSONS.length);
  for (const l of LESSONS) eq(l.level, levelOf(l.id), l.id); eq(LEVELS.map(x => x[0]), [1, 2, 3]);
});
test('dental: complete; recall at level 1, talk at level 2, either at level 3', () => {
  for (const l of LESSONS) {
    eq(l.repeat.length, 6, 'repeat ' + l.id); eq(l.role.turns.length, 4, 'role ' + l.id); ok(l.role.setup && l.role.who, 'setup ' + l.id); for (const t of l.role.turns) ok(t.them && t.you, l.id);
    ok(Boolean(l.recall) !== Boolean(l.talk), 'recall or talk ' + l.id); ok(l.level !== 1 || l.recall, 'level 1 has recall ' + l.id); ok(l.level !== 2 || l.talk, 'level 2 has talk ' + l.id);
    if (l.recall) { eq(l.talk, undefined, 'talk ' + l.id); eq(l.recall.length, 4, 'recall ' + l.id); eq(new Set(l.recall).size, 4); ok(l.recall.every(i => Number.isInteger(i) && i >= 0 && i < 6), l.id); }
    else { eq(l.recall, undefined, 'recall ' + l.id); ok(/[.?]$/.test(l.talk.question), 'question ' + l.id); eq(l.talk.hints.length, 3); const n = l.talk.sample.split(/(?<=[.?!]) /).length; ok(n >= 3 && n <= 5, `sample ${l.id}: ${n} sentences`); }
  }
});
test('dental: lines are short and speakable, never twice', () => {
  for (const l of LESSONS) for (const s of [...texts(l)].filter(s => s !== l.talk?.sample)) { const n = s.split(/\s+/).length, max = l.level === 1 ? 10 : 14; ok(n >= 2 && n <= max, `${l.id}: ${n} words: ${s}`); ok(!/\d/.test(s), s); }
  for (const l of LESSONS) if (l.talk) ok(!/\d/.test(l.talk.sample), l.talk.sample);
  const a = LESSONS.flatMap(lines); eq(a.filter((s, i) => a.indexOf(s) !== i), []);
  for (const s of [...a, ...Object.values(SOUNDS).flatMap(x => x.phrases)]) eq(score(s, s).pct, 100, s);
});
test('dental: lesson n works on the sound of work lesson n, with clinic phrases', () => {
  for (const l of LESSONS) eq(l.sound, PACKS.work.lessons[l.id - 1].sound, l.id);
  for (const [id, s] of Object.entries(SOUNDS)) { eq(s.phrases.length, 3, id); eq(s.tip, PACKS.work.sounds[id].tip); ok(!PACKS.work.sounds[id].phrases.includes(s.phrases[0]), id); }
});
test('dental meaning: every text of every lesson, lines in step', () => {
  eq(V.lessons.length, LESSONS.length); eq(V.setups.length, LESSONS.length);
  LESSONS.forEach((l, i) => {
    const v = V.lessons[i], q = s => /\?/.test(s);
    eq(v.lines, l.talk ? 19 : 14, 'lesson ' + l.id);
    for (const s of texts(l)) ok(marks(V.meaning(s) ?? ''), `lesson ${l.id}: ${s}`);
    [...l.repeat.map((s, n) => [s, v.repeat[n]]), ...l.role.turns.flatMap((t, n) => [[t.them, v.turns[n].them], [t.you, v.turns[n].you]]), ...l.talk ? [[l.talk.question, v.question]] : []].forEach(([en, vi]) => eq(q(vi), q(en), `lesson ${l.id}: ${en} / ${vi}`));
  });
  for (const id of Object.keys(SOUNDS)) { eq(V.phrases[id]?.length, 3, id); SOUNDS[id].phrases.forEach((s, n) => eq(V.meaning(s), V.phrases[id][n])); }
});
const said = l => [l.grammar.model, ...l.grammar.drills];
test('dental grammar: one pattern a lesson, a model and four drills that fill its one gap', () => {
  for (const l of LESSONS) {
    const g = l.grammar; ok(g && g.name && marks(g.vi), 'grammar ' + l.id); eq(g.frame.split('___').length, 2, g.frame); eq(g.drills.length, 4, 'drills ' + l.id);
    for (const d of said(l)) { eq(d.text, g.frame.replace('___', d.cue), d.text); ok(/[.?]$/.test(d.text), d.text); }
    eq(new Set(said(l).map(d => d.cue)).size, 5, 'cues ' + l.id);
  }
  eq(new Set(LESSONS.map(l => l.grammar.name)).size, COUNT);
});
test('dental grammar: sentences short and speakable, never a lesson line, no contractions', () => {
  const a = LESSONS.flatMap(lines), all = LESSONS.flatMap(l => said(l).map(d => d.text));
  eq(all.filter((s, i) => all.indexOf(s) !== i), []); eq(all.filter(s => a.includes(s)), []);
  for (const l of LESSONS) for (const { text: s } of said(l)) { const n = s.split(/\s+/).length; ok(n >= 2 && n <= (l.level === 1 ? 10 : 14), `${l.id}: ${s}`); ok(!/\d/.test(s), s); ok(!/'/.test(s), s); eq(score(s, s).pct, 100, s); }
});
test('dental grammar: Vietnamese for every sentence, a question for a question', () => {
  for (const l of LESSONS) for (const d of said(l)) { eq(V.meaning(d.text), d.vi, d.text); ok(marks(d.vi), d.vi); eq(/\?/.test(d.vi), /\?/.test(d.text), `${d.text} / ${d.vi}`); }
});
export const dentalWords = () => {
  const all = [...LESSONS.flatMap(texts), ...LESSONS.flatMap(l => said(l).map(d => d.text)), ...Object.values(SOUNDS).flatMap(s => [...s.phrases, ...s.pairs.flatMap(p => s.stress ? [p[0]] : p)])];
  return new Set(all.flatMap(t => t.split(/\s+/)).map(cleanWord).filter(Boolean));
};
test('dental meaning: every single word in the lessons', () => eq([...dentalWords()].filter(w => !V.words.get(w)), []));
test('dental meaning: work words keep their meaning unless the course has its own', () => { eq(V.words.get('board'), VI.work.words.get('board')); eq(VI.work.words.get('anna'), undefined); });

test('dental: word pairs of its own, 12 for each sound, told apart, with mouth shapes', () => {
  const work = new Set(Object.values(PACKS.work.sounds).flatMap(s => s.pairs.map(p => p.join('/'))));
  for (const [id, s] of Object.entries(SOUNDS)) {
    eq(s.pairs.length, 12, id); const words = s.pairs.flatMap(p => s.stress ? [p[0]] : p); eq(new Set(words).size, words.length, id);
    for (const [a, b] of s.pairs) ok(s.stress || score(a, b).pct === 0, `${id}: ${a}/${b}`);
    if (s.stress) { ok(s.pairs.every(([w, m]) => m.replace(/·/g, '').toLowerCase() === w), id); continue; }
    eq(s.shapes.length, 12, id); for (const w of words) { const r = shapesFor(s, w); ok(r && r.say.length + r.not.length > 0 && [...r.say, ...r.not].every(k => SHAPES[k]), `${id}: ${w}`); }
  }
  const all = Object.values(SOUNDS).flatMap(s => s.pairs.map(p => p.join('/'))), shared = all.filter(p => work.has(p));
  ok(shared.length < all.length / 3, `${shared.length} of ${all.length} pairs are the work course's`);
  for (const w of ['tests', 'boards', 'bugs', 'signals', 'interrupt', 'register']) ok(!Object.values(SOUNDS).some(s => s.pairs.flat().includes(w)), w);
});
