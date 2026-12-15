# Dental English: phone booking listening (design and plan)

Date: 2026-12-15. Branch: `feat/speaking-trainer`. Approved by the user (choices: fill in a booking form; a separate Listening tab).

## What it is

A **Listening** tab that appears only in the dental course. It has 12 phone calls in 3 levels, 4 calls in each level:

| Level | Calls | What makes it harder |
|---|---|---|
| 1 | 1–4 | slow and clear; the patient says everything plainly |
| 2 | 5–8 | normal speed; the details are spread through a conversation |
| 3 | 9–12 | faster; names are spelled, phone numbers are read out, the caller changes their mind |

## How a call works

1. **Listen to the call** (key P) plays every line. The patient's voice and the clinic's voice are different. **Slowly** (key S) plays the call at 70 % of that speed. She can play it as often as she likes, and no text is shown.
2. She fills in the booking form by tapping 1 of 4 options in each field: Name, Day, Time and Problem, plus Phone in level 3. The options are shown in a fixed order that differs from call to call, so the answer isn't always in the same place.
3. **Check** marks each field right (green) or wrong (red), with the right answer shown.
4. After checking, she can see the transcript. Each line shows the speaker, the English with selectable words, and the Vietnamese.
5. The best score of each call is saved in `state.listen[id] = { best, at }` and synced: the merge keeps the higher best. Listening doesn't count towards the streak.

## Files

- `app/dental-calls.js`: `CALLS` (the content). Each call has `{ id, level, title, lines: [[speaker, en, vi]], form: [{ key, answer, options }] }`.
- `app/listen.js`: `FIELDS`, `shown(options, id, n)` (the display order), `check(call, answers)` returning `{ fields, pct }`, `recordListen(state, id, pct, at)` and `mergeListen(a, b)`.
- `app/course.js`: `listening: true` for the dental course only.
- `app/schedule.js`: `newState().listen = {}`. `app/store.js`: the backup check accepts `listen`. `app/sync.js`: `merge` and `shared` include `listen`.
- `app/ui.js`: the Listening tab with its list of calls and the call view. Keys P, S and K (check) work there.
- `app/dental-vi.js`: meanings for the new words.

## Tests

- `tests/test_listen.mjs` checks:
  - the content: 12 calls, 4 per level; level 3 has a phone field
  - every field has 4 different options, one of them the answer
  - every line is translated, and every word has a meaning
  - the answer is not always in the same place
  - `check`, `recordListen` (keeps the best score) and `mergeListen`
- `tests/test_sync.mjs`: listening progress is shared, and the higher best wins.
- `tests/ui_smoke.mjs`:
  - the work course has no Listening tab
  - in the dental course, playing a call uses two voices
  - a wrong answer is marked wrong
  - the transcript appears after checking
  - the best score is saved

## Addition: implant consultations

Requested and approved on 2026-12-15. Calls 13–20 have `kind: 'consult'` (calls 1–12 have `kind: 'booking'`). They are levels 2, 2, 2, 2, 3, 3, 3, 3.

Instead of the booking form, each one has a consultation note: 3 to 5 of the fields in `CONSULT` (tooth, worry, choice, price, time needed, next step), in that order.

The Listening tab lists the two kinds in separate sections. Inside a call, the screen speaks of a *Consultation* and the *Consultant*.
