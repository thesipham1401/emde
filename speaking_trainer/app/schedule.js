// What to practise and when: weak words, streak, choice of lesson, the items of one session. Dates are local 'YYYY-MM-DD' strings.
import { cleanWord, isFunctionWord } from './score.js';

const RETURN_AFTER = [1, 2, 5];       // days until a weak word comes back, by how often it has been said well
const MIN_ATTEMPTS = 5, MAX_REVIEW = 8, NOT_RECENT = 7;

export const newState = () => ({ v: 1, history: [], weak: {}, mastered: [], gone: {}, vocab: {}, listen: {}, current: null, settings: {} });
export const dateKey = d => [d.getFullYear(), String(d.getMonth() + 1).padStart(2, '0'), String(d.getDate()).padStart(2, '0')].join('-');
export const addDays = (key, n) => { const [y, m, d] = key.split('-').map(Number); return dateKey(new Date(y, m - 1, d + n)); };

// at, and gone for mastered words: the moment of the latest change, so that two devices can be merged (sync.js).
// drilled: the word was practised on its own. Small words (they, then) count only then: in a sentence they are said lightly.
export function recordWord(state, word, ok, today, at = Date.now(), drilled = false) {
  const w = cleanWord(word), known = Object.hasOwn(state.weak, w) ? state.weak[w] : null;
  if (!w || (isFunctionWord(w) && !drilled)) return;
  if (!ok) {
    state.weak[w] = { box: 0, due: addDays(today, 1), misses: (known?.misses ?? 0) + 1, last: today, at };
    delete state.gone[w];
    state.mastered = state.mastered.filter(x => x !== w);
  } else if (known && known.due <= today) {
    known.box++; known.last = today; known.at = at;
    if (known.box < RETURN_AFTER.length) known.due = addDays(today, RETURN_AFTER[known.box]);
    else { delete state.weak[w]; state.mastered.push(w); state.gone[w] = at; }
  }
}

const hardestFirst = entries => entries.sort((a, b) => b[1].misses - a[1].misses).map(([w]) => w);
export const dueWords = (state, today) => hardestFirst(Object.entries(state.weak).filter(([, x]) => x.due <= today));
export const reviewWords = (state, today) =>
  [...dueWords(state, today), ...hardestFirst(Object.entries(state.weak).filter(([, x]) => x.due > today && x.box === 0 && x.last === today))].slice(0, MAX_REVIEW);

export function streak(history, today) {
  const days = new Set(history.map(h => h.date));
  let day = days.has(today) ? today : addDays(today, -1), n = 0;
  while (days.has(day)) { n++; day = addDays(day, -1); }
  return n;
}

export function pickLesson(state, lessons) {
  const lastDone = new Map(state.history.map((h, i) => [h.lesson, i]));
  const fresh = lessons.find(l => !lastDone.has(l.id));
  if (fresh) return fresh;
  const oldestFirst = [...lessons].sort((a, b) => lastDone.get(a.id) - lastDone.get(b.id));
  const weakIn = l => new Set([...l.repeat, ...l.role.turns.map(t => t.you)].join(' ').split(/\s+/).map(cleanWord).filter(w => Object.hasOwn(state.weak, w))).size;
  return oldestFirst.slice(0, lessons.length - NOT_RECENT).map(l => [weakIn(l), l]).reduce((a, b) => b[0] > a[0] ? b : a)[1];
}

// Within the chosen level; once all of it is done, the new lessons of the levels above, and then repeats of the level.
export function levelLesson(state, lessons, level = 1) {
  const done = new Set(state.history.map(h => h.lesson)), next = lessons.filter(l => l.level >= level && !done.has(l.id)).sort((a, b) => a.level - b.level || a.id - b.id)[0];
  return next ?? pickLesson(state, lessons.filter(l => l.level === level));
}

// Which of a sound’s three warm-up sets a lesson uses: it changes every 15 lessons.
export const warmSet = lesson => Math.floor((lesson.id - 1) / 15) % 3;

// grammar: false for a session begun before lessons had a grammar step, so its saved place still fits.
export function sessionItems(lesson, sound, set, review, grammar = true) {
  const pairs = sound.pairs.slice(set * 4, set * 4 + 4);
  return [
    ...pairs.flatMap(([a, b]) => sound.stress ? [{ step: 'warm', kind: 'word', text: a, mark: b }]
      : [{ step: 'warm', kind: 'pair', text: a, not: b }, { step: 'warm', kind: 'pair', text: b, not: a }]),
    { step: 'warm', kind: 'line', text: sound.phrases[set] },
    ...lesson.repeat.map(text => ({ step: 'repeat', kind: 'line', text })),
    ...(grammar && lesson.grammar ? lesson.grammar.drills.map(d => ({ step: 'grammar', kind: 'line', text: d.text, cue: d.show ?? d.cue, hide: true })) : []),
    ...lesson.role.turns.map(t => ({ step: 'role', kind: 'line', text: t.you, them: t.them })),
    ...(lesson.recall ?? []).map(i => ({ step: 'say', kind: 'line', text: lesson.repeat[i], hide: true })),
    ...(lesson.talk ? [{ step: 'talk', kind: 'talk' }] : []),
    ...review.map(text => ({ step: 'review', kind: 'word', text })),
  ];
}

// `results` maps item number to a score, or to null when the learner rated themselves.
export function finishSession(state) {
  const { date, lesson, results, wpm, secs } = state.current, all = Object.values(results), scored = all.filter(x => x !== null);
  const score = scored.length ? Math.round(scored.reduce((a, b) => a + b, 0) / scored.length) : null, counted = all.length >= MIN_ATTEMPTS;
  if (counted) state.history.push({ date, lesson, score, wpm, secs });
  state.current = null;
  return { counted, score };
}
