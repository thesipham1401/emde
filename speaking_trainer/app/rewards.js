// Rewards, all worked out from the progress itself: streak with freezes, XP and ranks, badges, the weekly goal.
// Nothing here is stored, so it syncs with the progress and counts sessions from before it existed. Dates are local 'YYYY-MM-DD' strings.
import { addDays, dateKey } from './schedule.js';

export const FREEZE_EVERY = 7, FREEZE_MAX = 2;

// Walks day by day from the first session: the streak on each practised day, freezes earned and used. Today counts only once practised.
export function streakInfo(history, today) {
  const days = [...new Set(history.map(h => h.date))].filter(d => d <= today).sort(), done = new Set(days);
  const on = new Map(), frozen = new Set();
  let run = 0, bank = 0, practised = 0, best = 0;
  if (days.length) for (let d = days[0]; d <= today; d = addDays(d, 1)) {
    if (done.has(d)) {
      run++; practised++; on.set(d, run); best = Math.max(best, run);
      if (practised % FREEZE_EVERY === 0) bank = Math.min(FREEZE_MAX, bank + 1);
    } else if (d === today) break;
    else if (bank > 0 && run > 0) { bank--; frozen.add(d); }
    else run = 0;
  }
  return { days: run, freezes: bank, frozen, best, on };
}

export const sessionXp = (h, firstOfDay) => 10 + Math.round((h.score ?? 0) / 10) + (firstOfDay ? 5 : 0);
export function totalXp(history) {
  const seen = new Set(); let xp = 0;
  for (const h of history) { xp += sessionXp(h, !seen.has(h.date)); seen.add(h.date); }
  return xp;
}
// Rank 1 from 0 XP; the next rank needs 100 XP more, then 150, 200 and so on.
export function rankOf(xp) {
  let rank = 1, start = 0, need = 100;
  while (xp >= start + need) { start += need; rank++; need += 50; }
  return { rank, into: xp - start, need };
}

export function weekProgress(history, today, goal = 5) {
  const [y, m, d] = today.split('-').map(Number), monday = addDays(today, -((new Date(y, m - 1, d).getDay() + 6) % 7));
  const done = new Set(history.map(h => h.date).filter(x => x >= monday && x <= today)).size;
  return { done, goal, reached: done >= goal, monday };
}

// Each badge: the date it was earned, or null and what is left. lessons: the course's lessons, for the levels.
const STREAKS = [3, 7, 14, 30, 60, 100], SESSIONS = [1, 10, 50], WORDS = [25, 100];
export function badges(state, lessons, today) {
  const history = [...state.history].sort((a, b) => a.date < b.date ? -1 : a.date > b.date ? 1 : 0), list = [];
  const { on, days } = streakInfo(history, today), firstAt = n => { for (const [d, run] of on) if (run >= n) return d; return null; };
  for (const n of STREAKS) list.push({ id: `streak${n}`, kind: 'streak', name: `${n} days in a row`, vi: `${n} ngày liên tiếp`, got: firstAt(n), left: `${n - days} more ${n - days === 1 ? 'day' : 'days'} in a row` });
  for (const n of SESSIONS) list.push({ id: `sessions${n}`, kind: 'sessions', name: n === 1 ? 'First session' : `${n} sessions`, vi: n === 1 ? 'Buổi học đầu tiên' : `${n} buổi học`, got: history[n - 1]?.date ?? null, left: `${n - history.length} more ${n - history.length === 1 ? 'session' : 'sessions'}` });
  list.push({ id: 'clear90', kind: 'clear', name: 'Crystal clear', vi: 'Nói thật rõ', about: 'A session at 90% or more', got: history.find(h => (h.score ?? 0) >= 90)?.date ?? null, left: 'A session at 90% or more' });
  for (const n of [...new Set(lessons.map(l => l.level))].sort()) {
    const ids = lessons.filter(l => l.level === n).map(l => l.id), first = new Map();
    for (const h of history) if (!first.has(h.lesson)) first.set(h.lesson, h.date);
    const missing = ids.filter(id => !first.has(id));
    list.push({ id: `level${n}`, kind: 'level', name: `Level ${n} complete`, vi: `Xong cấp ${n}`, got: missing.length ? null : ids.map(id => first.get(id)).sort().at(-1), left: `${missing.length} more ${missing.length === 1 ? 'lesson' : 'lessons'} of level ${n}` });
  }
  const mastered = (state.mastered ?? []).map(w => state.gone?.[w]).map(at => Number.isFinite(at) && at > 0 ? dateKey(new Date(at)) : today).sort();
  for (const n of WORDS) list.push({ id: `words${n}`, kind: 'words', name: `${n} words mastered`, vi: `Thuộc ${n} từ`, got: mastered[n - 1] ?? null, left: `${n - mastered.length} more ${n - mastered.length === 1 ? 'word' : 'words'} to master` });
  return list;
}
