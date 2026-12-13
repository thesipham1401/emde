// Vocabulary review: from the Vietnamese meaning back to the English word. Words come from lessons the learner has done.
import { LESSONS } from './lessons.js';
import { addDays } from './schedule.js';
import { cleanWord, isFunctionWord, score } from './score.js';
import { meaning } from './vi.js';

const RETURN_AFTER = [1, 3, 7, 16, 35, 90];       // days, by how often in a row the word was known
const ROUND = 10;
export const LEARNED = 4;                          // from here on a word comes back after a month or more

// { word, lesson, text }: text is the first sentence with the word. Forms with the same meaning (sensor, sensors) count as one word.
export const VOCABULARY = [];
const seen = new Set(), forms = new Set();
for (const l of LESSONS) for (const text of [...l.repeat, ...l.role.turns.map(t => t.you)]) for (const w of text.split(/\s+/)) {
  const word = cleanWord(w), form = word.slice(0, 3) + meaning(word);
  if (!word || word.length < 2 || word.includes("'") || isFunctionWord(word) || !meaning(word) || seen.has(word) || forms.has(form)) continue;
  seen.add(word); forms.add(form); VOCABULARY.push({ word, lesson: l.id, text });
}

// The sentence in pieces, with null where the word stood.
export function gap(text, word) {
  const out = [''];
  for (const part of text.split(/([\p{L}\p{N}'’-]+)/u)) if (cleanWord(part) === word) out.push(null, ''); else out[out.length - 1] += part;
  return out;
}

const entry = (state, w) => Object.hasOwn(state.vocab, w) ? state.vocab[w] : null;
export function recordRecall(state, word, known, today, at = Date.now()) {
  const old = entry(state, word);
  if (known && old && old.due > today) return;           // asked again on the same day: only the first answer counts
  const box = known ? Math.min((old?.box ?? 0) + 1, RETURN_AFTER.length - 1) : 0;
  state.vocab[word] = { box, due: addDays(today, RETURN_AFTER[box]), misses: (old?.misses ?? 0) + (known ? 0 : 1), last: today, at };
}

const dueNow = (state, today) => VOCABULARY.filter(x => entry(state, x.word)?.due <= today).sort((a, b) => { const p = state.vocab[a.word].due, q = state.vocab[b.word].due; return p < q ? -1 : p > q ? 1 : 0; });
function fresh(state) {
  const done = new Set(state.history.map(h => h.lesson));
  if (!done.size) done.add(1);
  return VOCABULARY.filter(x => done.has(x.lesson) && !entry(state, x.word));
}
export const round = (state, today) => [...dueNow(state, today), ...fresh(state)].slice(0, ROUND);
export function vocabStats(state, today) {
  const all = VOCABULARY.map(x => entry(state, x.word)).filter(Boolean);
  return { due: dueNow(state, today).length, fresh: fresh(state).length, learning: all.filter(x => x.box < LEARNED).length, learned: all.filter(x => x.box >= LEARNED).length };
}

// status: ok; same: another word with the same meaning; other; none. Any guess counts: this is about remembering the word, not about its sound.
export function judgeRecall(word, guesses) {
  if (!guesses.length) return { status: 'none' };
  if (guesses.some(g => score(word, g).pct === 100)) return { status: 'ok' };
  const synonym = guesses.find(g => alike(meaning(g), meaning(word)));
  return synonym ? { status: 'same', heard: synonym } : { status: 'other', heard: guesses[0] };
}
const alike = (a, b) => Boolean(a && b) && a.split(/[,;] /).some(x => b.split(/[,;] /).includes(x));
