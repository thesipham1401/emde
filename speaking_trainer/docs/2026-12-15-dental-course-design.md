# Dental clinic course: design

Date: 2026-12-15. Branch: `feat/speaking-trainer`.

## Goal

A second course in the speaking trainer for the user's wife. She is a beginner in English and works at a dental clinic with foreign patients. She does reception and booking, treatment consulting (selling treatments), and aftercare and follow-up. She practises on an iPhone (Safari).

The existing work-English course must keep working exactly as it does today.

## Approach

The app gets one codebase with two course packs. A link with `?course=dental` opens the dental course and is remembered on that device. Each course keeps its own saved progress and its own sync file.

## Content

30 lessons in 2 levels. Lesson ids are 1–30 and never change after publishing, because saved progress refers to them.

| Level | Lessons | Topics | Sentence length |
|---|---|---|---|
| 1. Front desk | 1–15 | greeting; name, phone and date of birth; numbers, times and dates; booking, changing and cancelling appointments; the waiting room; "where does it hurt?"; paying; saying goodbye | 3–7 words |
| 2. Consulting and aftercare | 16–30 | cleaning, fillings, crowns, implants, braces, whitening, veneers; prices, packages and payment plans; how long a treatment takes; aftercare instructions; follow-up calls; a complaint | 6–12 words |

Each lesson has:

- **sound:** one of the 15 existing sounds. The dental pack provides two clinic phrases for each sound, which replace the work phrases. The minimal pairs and tips stay the same.
- **repeat:** 6 sentences the staff member says.
- **role:** 4 exchanges with a **patient**. The patient speaks; she answers as the clinic staff.
- **Level 1 – recall** ("Say it in English"): 4 of the lesson's repeat sentences, listed in the lesson data (`recall: [indexes]`), so the translations already exist. She sees the Vietnamese, says the English from memory, is scored like Repeat, and then sees the English. This replaces Talk.
- **Level 2 – talk:** a short guided task, for example "Explain implants to a patient in 3 sentences", with 3 hints and a sample answer of 3–5 short sentences.

Vietnamese translations cover every sentence, exchange, hint and sample, plus every content word. Claude writes them. The wife reviews the dental terms used in her clinic.

## Code changes

- `app/course.js` (new) reads `?course=` from the URL. Allowed values are `work` (the default) and `dental`. The choice is saved under `speaking-trainer-course` and applies when there is no parameter. It exports:
  - `COURSE`
  - `storageKey(base)`: `base` for work, `base + '-dental'` for dental
  - per-course settings: title, level names, whether Vietnamese is shown by default
- `app/dental/lessons.js` (new) holds `LESSONS`, `LEVELS` and `PHRASES` (sound id → 2 phrases).
- `app/dental/vi.js` (new) holds the translation blocks and word meanings, in the format of `app/vi.js`.
- `app/lessons.js` and `app/vi.js` export the active course's lessons, sound phrases and meanings. Other modules keep importing them unchanged.
- `app/pictures.js`: about 15 new pictures (tooth, implant, braces, crown, toothbrush, calendar…).
- `app/store.js`: the progress key comes from `storageKey('speaking-trainer')`. `app/sync.js`: the gist file name comes from `storageKey('speaking-trainer') + '.json'`. The Azure and sync credentials stay per device and are shared by the two courses.
- `app/schedule.js`: `sessionItems` adds `recall` items when a lesson has them.
- `app/ui.js`:
  - shows a `recall` item: Vietnamese first, then the record button, then the scored words and the English
  - takes the level names from the course
  - in the dental course, starts with Vietnamese shown; she can still hide it
  - sets the title (document title and `apple-mobile-web-app-title`) from the course

## Error handling

An unknown `?course=` value falls back to `work`. A damaged dental progress record is handled the way `store.js` already handles damaged work progress.

## Testing

- All existing tests still pass. The work course is unchanged: same lessons, same key, same sync file.
- The lesson checks run on both packs:
  - 6 repeat sentences and 4 exchanges per lesson
  - level 1 lessons have 4 recall sentences
  - level 2 lessons have a talk
  - ids are 1–30
  - every sound has 2 dental phrases
- The translation checks run on both packs: every text translated, every content word with a meaning.
- New tests check `course.js` and that the storage key and sync file name follow the course.
- The UI smoke test also runs with `?course=dental`.
- The user tests on a real iPhone: speech recognition in Safari with lesson 1, done before the other 29 lessons are written. Claude cannot test this.

## Order of work

1. Course switch, storage and sync keys, recall step, and dental lesson 1 with its translations. Publish.
2. The wife tries lesson 1 on her iPhone.
3. Lessons 2–30, translations and pictures. Publish.

## Out of scope

- Chair-side phrases
- Talking to suppliers
- A third course
- Native iPhone app features beyond the existing Home Screen icon
