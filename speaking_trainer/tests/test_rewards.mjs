import { test, eq, ok } from './harness.mjs';
import { streakInfo, sessionXp, totalXp, rankOf, weekProgress, badges } from '../app/rewards.js';
import { addDays, newState } from '../app/schedule.js';
const T = '2026-12-19', day = (date, score = 80, lesson = 1) => ({ date, lesson, score, wpm: 100, secs: 600 });
const run = (from, n) => Array.from({ length: n }, (_, i) => day(addDays(from, i)));      // n days in a row from `from`
const lessons = [1, 2, 3].map(id => ({ id, level: id < 3 ? 1 : 2 }));

test('streak: days in a row, today counts once practised', () => {
  eq(streakInfo([], T).days, 0); eq(streakInfo(run(addDays(T, -2), 3), T).days, 3);
  eq(streakInfo(run(addDays(T, -3), 3), T).days, 3);                          // yesterday was the last: still alive
  eq(streakInfo(run(addDays(T, -4), 3), T).days, 0);                          // missed yesterday, no freeze
});
test('streak: a freeze for every 7 days practised, at most 2', () => {
  eq(streakInfo(run(addDays(T, -6), 7), T).freezes, 1); eq(streakInfo(run(addDays(T, -13), 14), T).freezes, 2); eq(streakInfo(run(addDays(T, -27), 28), T).freezes, 2);
});
test('streak: a missed day uses a freeze and the streak goes on', () => {
  const h = [...run('2026-12-01', 7), ...run('2026-12-09', 3)], s = streakInfo(h, '2026-12-11');
  eq(s.days, 10); eq(s.freezes, 0); eq([...s.frozen], ['2026-12-08']);
});
test('streak: two missed days with one freeze break it', () => {
  const s = streakInfo([...run('2026-12-01', 7), ...run('2026-12-10', 2)], '2026-12-11'); eq(s.days, 2); eq(s.best, 7);
});
test('streak: today not practised yet uses no freeze', () => { const s = streakInfo(run(addDays(T, -7), 7), T); eq(s.days, 7); eq(s.freezes, 1); eq(s.frozen.size, 0); });
test('streak: two sessions on a day count once; sessions after today are ignored', () => { eq(streakInfo([day(T), day(T)], T).days, 1); eq(streakInfo([day(addDays(T, 1))], T).days, 0); });

test('xp: 10, a tenth of the score, 5 more for the first of the day', () => {
  eq(sessionXp(day(T, 80), true), 23); eq(sessionXp(day(T, null), false), 10); eq(totalXp([day(T, 80), day(T, 100), day(addDays(T, 1), 0)]), 23 + 20 + 15);
});
test('rank: 100 XP to rank 2, then 50 more each time', () => {
  eq(rankOf(0), { rank: 1, into: 0, need: 100 }); eq(rankOf(99).rank, 1); eq(rankOf(100), { rank: 2, into: 0, need: 150 }); eq(rankOf(250), { rank: 3, into: 0, need: 200 }); eq(rankOf(449).rank, 3);
});
test('week: days practised since Monday against the goal', () => {
  const w = weekProgress([day('2026-12-14'), day('2026-12-14'), day('2026-12-16'), day('2026-12-13')], T, 3);      // 19 Dec 2026 is a Saturday
  eq(w, { done: 2, goal: 3, reached: false, monday: '2026-12-14' });
  ok(weekProgress(run('2026-12-14', 5), T).reached);
});
test('badges: dates earned, what is left', () => {
  const s = newState(); s.history = [...run('2026-12-01', 3).map((h, i) => ({ ...h, lesson: i + 1 })), day('2026-12-05', 95)];
  s.mastered = ['sensor']; s.gone = { sensor: new Date(2026, 11, 4, 9).getTime() };
  const b = Object.fromEntries(badges(s, lessons, T).map(x => [x.id, x]));
  eq(b.streak3.got, '2026-12-03'); eq(b.streak7.got, null); eq(b.sessions1.got, '2026-12-01'); eq(b.sessions10.left, '6 more sessions');
  eq(b.clear90.got, '2026-12-05'); eq(b.level1.got, '2026-12-02'); eq(b.level2.got, '2026-12-03'); eq(b.words25.left, '24 more words to master');
  eq(badges(newState(), lessons, T).filter(x => x.got).length, 0);
});
test('badges: a freeze keeps a long streak badge going', () => { const s = newState(); s.history = [...run('2026-11-01', 7), ...run('2026-11-09', 7)]; eq(badges(s, lessons, T).find(x => x.id === 'streak14').got, '2026-11-15'); });
