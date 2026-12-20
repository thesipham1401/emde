import { test, eq, ok } from './harness.mjs';
import { itemsOf, mistakeFor } from '../tools/walk.mjs';
import { PACKS } from '../app/lessons.js';
import { pairResult, score } from '../app/score.js';
const first = PACKS.work.lessons[0];

test('walk: the mistake in a word pair is the other word', () => eq(mistakeFor({ kind: 'pair', text: 'card', not: 'car' }, 'work', first), 'car'));
test('walk: in a sentence, the first word with a partner is swapped', () => eq(mistakeFor({ kind: 'line', text: 'The firmware card, please.' }, 'work', { ...first, repeat: [] }), 'The firmware car please'));
test('walk: without a partner, the last word that carries meaning is missing', () => eq(mistakeFor({ kind: 'line', text: 'The firmware is for you.' }, 'work', first), 'The is for you'));
test('walk: a single word becomes its partner, or another word', () => { eq(mistakeFor({ kind: 'word', text: 'card' }, 'work', first), 'car'); const other = mistakeFor({ kind: 'word', text: 'firmware' }, 'work', first); ok(other && other !== 'firmware', other); });
test('walk: every mistake in both courses is one the app should catch, every right answer passes', () => {
  for (const [course, { lessons }] of Object.entries(PACKS)) for (const l of lessons) for (const item of itemsOf(course, l)) {
    if (item.kind === 'talk') continue;
    const wrong = mistakeFor(item, course, l), where = `${course} ${l.id}: ${item.text} / ${wrong}`;
    ok(wrong, where);
    if (item.kind === 'pair') { eq(pairResult(item.text, item.not, [wrong]).status, 'partner', where); eq(pairResult(item.text, item.not, [item.text]).status, 'ok', where); }
    else { ok(score(item.text, wrong).pct < 100, where); eq(score(item.text, item.text).pct, 100, where); }
  }
});
