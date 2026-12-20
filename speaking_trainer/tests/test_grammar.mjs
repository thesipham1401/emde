import { test, eq, ok } from './harness.mjs';
import { PACKS } from '../app/lessons.js';
import { VI } from '../app/vi.js';
import { score } from '../app/score.js';
import { sessionItems } from '../app/schedule.js';
const marks = s => /[àáảãạăằắẳẵặâầấẩẫậđèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵ]/i.test(s);
const said = l => [l.grammar.model, ...l.grammar.drills];
const lines = l => [...l.repeat, ...l.role.turns.map(t => t.you)];

test('grammar: where the pattern is a small word, the cue doesn’t give it away', () => {
  const shown = n => sessionItems(PACKS.dental.lessons[n - 1], PACKS.dental.sounds.ae, 0, []).filter(x => x.step === 'grammar').map(x => x.cue);
  eq(shown(10), ['X-ray', 'filling', 'implant', 'check-up']); eq(shown(11), ['cash', 'bank transfer', 'the front desk', 'after the treatment']); eq(shown(1)[0], PACKS.dental.lessons[0].grammar.drills[0].cue);
});

for (const course of ['work', 'dental']) {
  const { lessons: LESSONS } = PACKS[course], V = VI[course];
  test(`${course} grammar: one pattern a lesson, a model and four drills that fill its one gap`, () => {
    for (const l of LESSONS) {
      const g = l.grammar; ok(g && g.name && marks(g.vi), 'grammar ' + l.id); eq(g.frame.split('___').length, 2, g.frame); eq(g.drills.length, 4, 'drills ' + l.id);
      for (const d of said(l)) { eq(d.text, g.frame.replace('___', d.cue), d.text); ok(/[.?]$/.test(d.text), d.text); }
      eq(new Set(said(l).map(d => d.cue)).size, 5, 'cues ' + l.id);
    }
    eq(new Set(LESSONS.map(l => l.grammar.name)).size, LESSONS.length);
  });
  test(`${course} grammar: sentences short and speakable, never a lesson line, no contractions`, () => {
    const a = LESSONS.flatMap(lines), all = LESSONS.flatMap(l => said(l).map(d => d.text));
    eq(all.filter((s, i) => all.indexOf(s) !== i), []); eq(all.filter(s => a.includes(s)), []);
    for (const l of LESSONS) for (const { text: s } of said(l)) { const n = s.split(/\s+/).length; ok(n >= 2 && n <= (l.level === 1 ? 10 : 14), `${l.id}: ${s}`); ok(!/\d/.test(s), s); ok(!/['’]/.test(s), s); eq(score(s, s).pct, 100, s); }
  });
  test(`${course} grammar: Vietnamese for every sentence, a question for a question`, () => {
    for (const l of LESSONS) for (const d of said(l)) { eq(V.meaning(d.text), d.vi, d.text); ok(marks(d.vi), d.vi); eq(/\?/.test(d.vi), /\?/.test(d.text), `${d.text} / ${d.vi}`); }
  });
}
