# /improve-trainer: implementation plan

Spec: `2026-12-20-improve-trainer-design.md`. Built in one session, in this order; each task ends with passing tests and a commit. Plain Node and headless Edge, no packages. Paths are in `speaking_trainer/` unless they start with `.claude/`.

### Task 1: Browser helper

- Create `tests/browser.mjs`, change `tests/ui_smoke.mjs` to use it.
- Produces `openBrowser({ shots, width, height, extra })` → `{ url, problems, call, js, text, click, key, until, size, scheme, shot, tab, lesson, close }`. `extra`: more script to run before the page.
- [ ] Run the smoke test before, and note the number of checks.
- [ ] Move the code; the same checks pass after.

### Task 2: Choosing lessons and keeping findings

- Create `tools/findings.mjs`, `review/findings.json`, `tests/test_findings.mjs`.
- Produces `parseLessons('1-3,5')` → `[1,2,3,5]`, `lessonHash(course, id)`, `nextLessons(state, { course, count, hash })` → `[[course, id]]`, `addFindings(state, list, date)` → `{ added, skipped }`, `setStatus(state, ids, status)`, `markChecked(state, course, ids, date, hash)`.
- [ ] Failing tests, then the functions, then the command line (`next`, `known`, `add`, `checked`, `list`, `set`).

### Task 3: Walker

- Move `setOf` from `app/ui.js` to `app/schedule.js` as `warmSet(lesson)`, so the walker and the app agree on the warm-up.
- Create `tools/walk.mjs`, `tests/test_walk.mjs`.
- Produces `mistakeFor(item, course, lesson)` → text; the command writes `<course>-<n>.txt`, screenshots and `walk.json`.
- [ ] Failing tests: the mistake for each kind of item; every mistake in both courses is below 100 % in `app/score.js`.
- [ ] Walk lesson 1 of each course and read the output and the screenshots.

### Task 4: Tester and command

- Create `.claude/agents/trainer-tester.md` (tools: Read, Grep, Glob) and `.claude/skills/improve-trainer/SKILL.md`; add a section to `README.md`.
- [ ] Plant a wrong translation, an unnatural sentence and a page error in a temporary copy, walk it, run the tester: it must find all three.
- [ ] All tests and the smoke test pass.
