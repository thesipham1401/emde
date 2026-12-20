import { test, eq, ok } from './harness.mjs';
import { addFindings, lessonHash, markChecked, newReview, nextLessons, parseLessons, setStatus } from '../tools/findings.mjs';
const throws = (fn, part) => { try { fn(); } catch (e) { ok(e.message.includes(part), e.message); return; } throw new Error('did not refuse: ' + part); };
const finding = (more = {}) => ({ course: 'dental', lesson: 3, item: 'Please take a seat.', kind: 'vietnamese', severity: 'high', proof: 'Xin mời đứng.', problem: 'It says stand.', fix: 'Mời anh chị ngồi.', ...more });
const same = () => 'h1';

test('review: lesson numbers', () => { eq(parseLessons('1-3,5', 'dental'), [1, 2, 3, 5]); eq(parseLessons('4', 'work'), [4]); eq(parseLessons('2,1-2', 'work'), [1, 2]); });
test('review: lesson numbers that make no sense', () => { for (const s of ['', '0', '3-1', 'x', '1-', '36-38']) throws(() => parseLessons(s, 'dental'), 'lessons'); });
test('review: the first run takes both courses in turn', () => eq(nextLessons(newReview(), { count: 4, hash: same }), [['dental', 1], ['dental', 2], ['work', 1], ['work', 2]]));
test('review: one course', () => eq(nextLessons(newReview(), { course: 'work', count: 2, hash: same }), [['work', 1], ['work', 2]]));
test('review: unchecked lessons first, then the oldest', () => {
  const s = newReview(), all = [...Array(37)].map((_, i) => i + 1);
  markChecked(s, 'dental', [1, 2], '2026-12-20', same); eq(nextLessons(s, { course: 'dental', count: 2, hash: same }), [['dental', 3], ['dental', 4]]);
  markChecked(s, 'dental', all, '2026-12-21', same); markChecked(s, 'dental', [7, 9], '2026-12-01', same);
  eq(nextLessons(s, { course: 'dental', count: 3, hash: same }), [['dental', 7], ['dental', 9], ['dental', 1]]);
});
test('review: a changed lesson counts as not checked', () => { const s = newReview(); markChecked(s, 'dental', [1, 2, 3], '2026-12-20', same); eq(nextLessons(s, { course: 'dental', count: 2, hash: (c, n) => n === 2 ? 'h2' : 'h1' }), [['dental', 2], ['dental', 4]]); });
test('review: the hash is steady and tells lessons apart', () => { ok(/^[0-9a-f]{12}$/.test(lessonHash('dental', 1))); eq(lessonHash('dental', 1), lessonHash('dental', 1)); ok(lessonHash('dental', 1) !== lessonHash('dental', 2) && lessonHash('work', 1) !== lessonHash('dental', 1)); });
test('review: findings get numbers, the date and open', () => {
  const s = newReview(), r = addFindings(s, [finding(), finding({ lesson: 4 })], '2026-12-20');
  eq([r.added.map(f => f.id), r.skipped.length], [[1, 2], 0]); eq([s.findings[0].status, s.findings[0].found], ['open', '2026-12-20']);
});
test('review: rejected and open findings don’t come back, fixed ones may', () => {
  const s = newReview(), again = () => addFindings(s, [finding({ problem: 'said in other words', proof: 'mời đứng' })], '2026-12-21').added.length;
  addFindings(s, [finding()], '2026-12-20'); eq(again(), 0); setStatus(s, [1], 'rejected'); eq(again(), 0); setStatus(s, [1], 'fixed'); eq(again(), 1);
  eq(addFindings(s, [finding({ kind: 'english' })], '2026-12-21').added.length, 1, 'another kind of problem at the same place');
});
test('review: bad findings are refused, and then nothing is added', () => {
  const s = newReview();
  for (const [bad, why] of [[{ kind: 'style' }, 'kind'], [{ severity: 'huge' }, 'severity'], [{ lesson: 99 }, 'lesson'], [{ course: 'x' }, 'course'], [{ proof: ' ' }, 'proof'], [{ fix: undefined }, 'fix']]) throws(() => addFindings(s, [finding(), finding(bad)], '2026-12-20'), why);
  throws(() => addFindings(s, Array(16).fill(finding()), '2026-12-20'), '15'); eq(s.findings, []);
});
test('review: an unknown number or status is refused', () => { const s = newReview(); addFindings(s, [finding()], '2026-12-20'); throws(() => setStatus(s, [1, 7], 'fixed'), '7'); throws(() => setStatus(s, [1], 'done'), 'status'); eq(s.findings[0].status, 'open'); });
