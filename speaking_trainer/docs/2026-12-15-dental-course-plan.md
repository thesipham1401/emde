# Dental clinic course: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a second course, *Dental English*, for a beginner at a dental clinic with foreign patients. It opens with `?course=dental` and keeps its own progress.

**Architecture:**
- `app/course.js` picks the course once, at start-up.
- `lessons.js` and `vi.js` export the active course's content. Both packs also stay available by name, so tests can check both.
- Storage, sync and UI read the course for:
  - storage keys and the sync file name
  - the page title and level names
  - showing Vietnamese by default
  - the new "Say it in English" step

**Tech stack:** plain ES modules in the browser, no build step. Tests: `node tests/run_tests.mjs` (the harness in `tests/harness.mjs`) and `node tests/ui_smoke.mjs` (headless Edge).

Spec: `docs/2026-12-15-dental-course-design.md`.

## Global constraints

- The work course is unchanged in behaviour:
  - same 60 lessons
  - storage key `speaking-trainer`
  - sync file `speaking-trainer.json`
  - sync config key `speaking-trainer-sync`
  - Vietnamese hidden by default
- Dental keys:
  - progress `speaking-trainer-dental`
  - sync config `speaking-trainer-sync-dental`
  - gist file `speaking-trainer-dental.json`
- The Azure key (`speaking-trainer-azure`) is shared by both courses on a device.
- Dental lesson ids are 1–30 and must never change. Lessons 1–15 are level 1, and 16–30 are level 2.
- Dental lesson n uses the same sound as work lesson n.
- Dental lines are 3–14 words, contain no digits (numbers written as words), and no line appears twice.
- Level 1 lessons have `recall` (4 indexes into `repeat`) and no `talk`. Level 2 lessons have `talk` (a question, 3 hints, a sample of 3–5 sentences) and no `recall`.
- Every dental text has a Vietnamese translation, and every word in the dental lessons has a meaning.

## File map

| File | Change |
|---|---|
| `app/course.js` | new: `pickCourse`, `COURSE`, `storageKey`, `COURSE_INFO`, `INFO` |
| `app/dental-lessons.js` | new: `DENTAL_LESSONS`, `DENTAL_PHRASES`, `DENTAL_LEVELS` |
| `app/dental-vi.js` | new: `BLOCKS`, `SETUPS`, `PHRASES`, `WORDS` (raw text, same format as `app/vi.js`) |
| `app/lessons.js` | `PACKS = { work, dental }`; `LESSONS`, `SOUNDS`, `LEVELS` = active pack |
| `app/vi.js` | parsing becomes functions; `VI = { work, dental }`; `meaning` = active pack |
| `app/store.js` | key from `storageKey` |
| `app/sync.js` | file and config key from `storageKey`; `createSync` accepts `file` and `key` |
| `app/schedule.js` | `sessionItems` adds `say` items; `talk` only when the lesson has one |
| `app/ui.js` | steps per lesson, `say` item, levels from the pack, Vietnamese default, title |
| `app/pictures.js` | dental pictures |
| `tests/test_course.mjs`, `tests/test_dental.mjs` | new |
| `tests/test_schedule.mjs`, `tests/run_tests.mjs`, `tests/ui_smoke.mjs` | extended |

---

### Task 1: Course selection, keys and sync

**Files:**
- Create: `app/course.js`, `tests/test_course.mjs`
- Modify: `app/store.js:3`, `app/sync.js:5-6,40,68`, `tests/run_tests.mjs`

**Interfaces:**
- Produces:
  - `pickCourse(search: string, storage): 'work'|'dental'`
  - `COURSE`
  - `storageKey(base: string, course = COURSE): string`
  - `INFO = { work: { name, lines, showVi }, dental: {...} }`
  - `COURSE_INFO = INFO[COURSE]`
  - `createSync({ ..., file = FILE, key = KEY })`

- [ ] **Step 1: Failing tests** in `tests/test_course.mjs`:

```js
import { test, eq } from './harness.mjs';
import { pickCourse, storageKey, COURSE } from '../app/course.js';
const memory = (m = {}) => ({ m, getItem: k => m[k] ?? null, setItem: (k, v) => { m[k] = String(v); } });

test('course: work by default, also in node', () => { eq(COURSE, 'work'); eq(pickCourse('', memory()), 'work'); });
test('course: ?course=dental is chosen and remembered', () => { const s = memory(); eq(pickCourse('?course=dental', s), 'dental'); eq(pickCourse('', s), 'dental'); eq(pickCourse('?course=work', s), 'work'); eq(pickCourse('', s), 'work'); });
test('course: an unknown course falls back to work', () => { eq(pickCourse('?course=evil', memory()), 'work'); eq(pickCourse('', memory({ 'speaking-trainer-course': 'x' })), 'work'); });
test('course: keys of the work course are as before', () => { eq(storageKey('speaking-trainer', 'work'), 'speaking-trainer'); eq(storageKey('speaking-trainer', 'dental'), 'speaking-trainer-dental'); });
```

In `tests/test_sync.mjs`, add a test: a sync created with `file: 'speaking-trainer-dental.json'` writes that file and not `speaking-trainer.json`. Use the existing `fakeGithub` and the `device` helper, giving `file` to `createSync`.

- [ ] **Step 2:** Run `node tests/run_tests.mjs course`. Expected: FAIL (module not found).
- [ ] **Step 3: Implement** `app/course.js`:

```js
// Which course this page shows: ?course=dental chooses one and is remembered on the device; without it, the last choice, else work.
const KEY = 'speaking-trainer-course';
export const INFO = {
  work: { name: 'Speaking trainer', lines: 'Six sentences for work', showVi: false },
  dental: { name: 'Dental English', lines: 'Six sentences for the clinic', showVi: true },
};
export function pickCourse(search, storage) {
  const asked = new URLSearchParams(search).get('course');
  let course = asked ?? storage?.getItem(KEY);
  if (!Object.hasOwn(INFO, course ?? '')) course = 'work';
  if (asked !== null) try { storage.setItem(KEY, course); } catch { /* remembered until the page closes */ }
  return course;
}
export const COURSE = (() => { try { return pickCourse(location.search, localStorage); } catch { return 'work'; } })();     // node has no location
export const COURSE_INFO = INFO[COURSE];
export const storageKey = (base, course = COURSE) => course === 'work' ? base : `${base}-${course}`;
```

In `store.js`: `const KEY = storageKey('speaking-trainer');`.

In `sync.js`:
- `export const FILE = storageKey('speaking-trainer') + '.json'; const KEY = storageKey('speaking-trainer-sync')`
- `createSync({ …, file = FILE, key = KEY })`, using `file` and `key` in place of the constants inside it
- gist description: `` `Progress of the speaking trainer${file === 'speaking-trainer.json' ? '' : ' (' + file + ')'}` ``

Add `import './test_course.mjs';` to `run_tests.mjs`.

- [ ] **Step 4:** Run `node tests/run_tests.mjs`. Expected: all pass.
- [ ] **Step 5:** Commit: `feat(speaking-trainer): course switch with its own progress and sync file`.

### Task 2: Course packs in lessons.js and vi.js, and the "say" step in the schedule

**Files:**
- Create: `app/dental-lessons.js`, `app/dental-vi.js` (lesson 1 only at first), `tests/test_dental.mjs`
- Modify: `app/lessons.js`, `app/vi.js`, `app/schedule.js:53-65`, `tests/test_schedule.mjs`, `tests/run_tests.mjs`

**Interfaces:**
- Produces:
  - `PACKS: { work: { lessons, sounds, levels }, dental: {…} }` from `lessons.js`
  - `LESSONS`, `SOUNDS`, `LEVELS` (the active pack)
  - `VI: { work: { lessons, phrases, words, meaning }, dental: {…} }` from `vi.js`
  - `meaning`, `VI_LESSONS`, `VI_PHRASES`, `VI_WORDS` (the active pack)
  - `LEVELS`: `[[n, name, description], …]`
  - `sessionItems` makes items `{ step: 'say', kind: 'line', text, hide: true }`

- [ ] **Step 1: Failing tests.**

In `test_schedule.mjs`:

```js
test('session: a lesson with recall has Say-it steps instead of the talk', () => {
  const l = { ...lessons[0], repeat: ['a b c', 'd e f', 'g h i', 'j k l'], recall: [0, 2], talk: undefined }, it = sessionItems(l, sound, 0, []);
  eq(it.filter(x => x.step === 'say').map(x => [x.text, x.hide]), [['a b c', true], ['g h i', true]]); eq(it.some(x => x.step === 'talk'), false);
});
```

`tests/test_dental.mjs` checks:
- `PACKS.dental` lessons in order from 1, levels 1 then 2
- each lesson has 6 repeat and 4 turns, with a setup and a who
- level 1: `recall` has 4 distinct indexes 0–5, and there is no talk
- level 2: talk with 3 hints and a sample of 3–5 sentences, and no recall
- lines 3–14 words, no digits, no repeats, each scoring 100 against itself
- the sound of lesson n equals `PACKS.work.lessons[n-1].sound`
- `PACKS.dental.sounds[id].phrases` has 2 phrases for each sound, and the pairs are the same as work
- `VI.dental`:
  - lines in step (14 for level 1, 19 for level 2)
  - every text translated, with a Vietnamese mark
  - questions stay questions
  - every word of the dental lessons, setups, phrases and pairs has `VI.dental.words.get(w)`

While only lesson 1 exists, the count check is `>= 1`. Task 4 changes it to exactly 30.

- [ ] **Step 2:** Run. Expected: FAIL.
- [ ] **Step 3: Implement.**

`app/schedule.js`, in `sessionItems`:
- after the role items: `...(lesson.recall ?? []).map(i => ({ step: 'say', kind: 'line', text: lesson.repeat[i], hide: true })),`
- replace the talk item with `...(lesson.talk ? [{ step: 'talk', kind: 'talk' }] : []),`

`app/lessons.js`:
- rename the existing array to `const WORK = [...]`
- move `LEVELS` from `ui.js` here as `WORK_LEVELS`
- at the end:

```js
import { COURSE } from './course.js';
import { DENTAL_LESSONS, DENTAL_PHRASES, DENTAL_LEVELS } from './dental-lessons.js';
const withPhrases = phrases => Object.fromEntries(Object.entries(SOUNDS_WORK).map(([id, s]) => [id, { ...s, phrases: phrases[id] }]));
export const PACKS = { work: { lessons: WORK, sounds: SOUNDS_WORK, levels: WORK_LEVELS }, dental: { lessons: DENTAL_LESSONS, sounds: withPhrases(DENTAL_PHRASES), levels: DENTAL_LEVELS } };
export const { lessons: LESSONS, sounds: SOUNDS, levels: LEVELS } = PACKS[COURSE];
```

(`SOUNDS` is renamed internally to `SOUNDS_WORK`. Imports go at the top of the file.)

`app/dental-lessons.js` exports:
- `DENTAL_LEVELS = [[1, 'Front desk', 'Greeting patients, booking, paying: short phrases.'], [2, 'Consulting and aftercare', 'Explaining treatments, prices and care after a visit.']]`
- `DENTAL_PHRASES` (2 clinic phrases for each of the 15 sound ids)
- `DENTAL_LESSONS`, with ids and levels added the same way as `WORK`. It has its own `role` and `talk` helpers.

`app/vi.js`:
- split the parsing into `parseBlocks(text)`, which handles 14- and 19-line blocks (talk fields only when there are 19), `parseWords(text)`, and `textsFor(lessons, sounds, viLessons, setups, phrases)`
- export `VI = { work: pack(...), dental: pack(...) }`, where the dental words are `new Map([...workWords, ...dentalWords])` so shared words keep one meaning and dental ones override
- export `meaning`, `VI_LESSONS`, `VI_PHRASES` and `VI_WORDS` from `VI[COURSE]`
- the existing tests of the work pack keep passing unchanged

- [ ] **Step 4:** Run `node tests/run_tests.mjs`. Expected: all pass.
- [ ] **Step 5:** Commit: `feat(speaking-trainer): course packs and Say-it step, dental lesson 1`.

### Task 3: UI for the course and the Say-it step

**Files:** Modify `app/ui.js` and `app/style.css`; extend `tests/ui_smoke.mjs`.

- [ ] **Step 1: Changes to `ui.js`.**
- Import `LEVELS` from `lessons.js` and `COURSE_INFO` from `course.js`.
- Remove the local `LEVELS`.
- Add `{ id: 'say', name: 'Say it in English', min: 2 }` to `STEPS` before talk.
- Add `const stepsOf = lesson => STEPS.filter(s => s.id === 'say' ? lesson.recall : s.id === 'talk' ? lesson.talk : true);`.
- In the today view: use `stepsOf(lesson)` for the route, `detail.repeat = COURSE_INFO.lines`, `detail.say = 'From Vietnamese, without the text'`, and `detail.talk = lesson.talk?.question`.
- In the practice bar: use `stepsOf(lesson)`.
- Set `INTRO.say = 'Say it in English'`.
- In `practiceView`:
  - `revealed = COURSE_INFO.showVi`
  - opening voice skipped for `item.hide`
  - for a hidden item that has no result yet, `#line` holds `h('p.prompt', { lang: 'vi' }, meaning(item.text))` in place of the sentence
- In `record`: don't replace `#line` when `item.hide` (the result shows the English through `judgeWords`).
- In `controls`, for `item.hide`, add `btn('answer', 'A', 'Show English', { onclick: () => $('line').replaceChildren(sentence(item)) })`.
- In `render()`: brand `COURSE_INFO.name`, and at start-up set `document.title = COURSE_INFO.name` and an `apple-mobile-web-app-title` meta with the same name.
- In the settings checkbox label: keep as is.
- CSS: `.prompt` is large text, like `.line`.

- [ ] **Step 2: `ui_smoke.mjs`.** After the existing run, open `?course=dental` and check:
  - the brand reads "Dental English"
  - Today shows "Front desk"
  - localStorage has no `speaking-trainer-dental` before starting
  - after starting lesson 1, `speaking-trainer-dental` is written and `speaking-trainer` is unchanged
  - the meaning is visible on the first repeat item
  - a "say" item shows the Vietnamese prompt and no English until recording with `__say` set to the sentence, after which the line shows the English words marked clear
- [ ] **Step 3:** Run `node tests/run_tests.mjs` and `node tests/ui_smoke.mjs`. Expected: all ok.
- [ ] **Step 4:** Commit: `feat(speaking-trainer): dental course in the UI, Say-it step`.

### Task 4: Lessons 2–30, translations and pictures

**Files:** Modify `app/dental-lessons.js`, `app/dental-vi.js`, `app/pictures.js`, `tests/test_dental.mjs`.

Lesson plan (title · who · topic):

| # | Title | Sound | # | Title | Sound |
|---|---|---|---|---|---|
| 1 | Welcome to the clinic | finalT | 16 | A check-up and cleaning | finalT |
| 2 | Name and phone number | finalS | 17 | Fillings | finalS |
| 3 | Booking an appointment | finalK | 18 | Crowns | finalK |
| 4 | Days and times | thin | 19 | Implants | thin |
| 5 | Changing an appointment | this | 20 | Braces and clear aligners | this |
| 6 | In the waiting room | sh | 21 | Teeth whitening | sh |
| 7 | The patient form | ch | 22 | Veneers | ch |
| 8 | Where does it hurt? | z | 23 | Root canal treatment | z |
| 9 | Toothache and emergencies | ee | 24 | Packages and payment plans | ee |
| 10 | Our prices | ae | 25 | How many visits it takes | ae |
| 11 | Paying the bill | lr | 26 | After a tooth is taken out | lr |
| 12 | On the phone | clusters | 27 | Caring for new teeth | clusters |
| 13 | Finding the clinic | ed | 28 | The follow-up call | ed |
| 14 | Insurance and receipts | stress | 29 | A nervous patient | stress |
| 15 | See you next time | pb | 30 | Handling a complaint | pb |

The other person is always a patient (or a patient's relative on the phone). She speaks as the clinic staff.

- [ ] **Step 1:** Change the count check in `test_dental.mjs` to exactly 30 (15 at level 1, 15 at level 2). Run: FAIL.
- [ ] **Step 2:** Write lessons 2–30 and their translations, setups and word meanings. Run until `test_dental` passes. The missing-word list in the test output tells you which meanings to add.
- [ ] **Step 3:** Add pictures for dental words in `pictures.js`: tooth 🦷, toothbrush 🪥, calendar 📅, phone 📞, money 💵, card 💳, pain/hurt 😣, smile 😁, plus drawings for implant, crown, braces and filling. `test_pictures` must accept words from either pack. Change its word set to the union of both packs' words.
- [ ] **Step 4:** Run `node tests/run_tests.mjs` and `node tests/ui_smoke.mjs`. Expected: all pass.
- [ ] **Step 5:** Commit: `feat(speaking-trainer): dental course lessons 2-30`.

### Task 5: Docs and publish

- [ ] README: a section on the dental course, the link `https://thesipham1401.github.io/emde/?course=dental`, and how to add it to the iPhone Home Screen (Safari → Share → Add to Home Screen).
- [ ] Commit, then `node tools/publish.mjs`.
- [ ] Check the published link loads the dental course: `SITE=https://thesipham1401.github.io/emde/ node tests/ui_smoke.mjs`, or fetch the page and the modules.
