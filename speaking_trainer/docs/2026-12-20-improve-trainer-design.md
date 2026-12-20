# /improve-trainer: an agent that tests the trainer and upgrades it

Design agreed with the user on 2026-12-20. Goal: find and fix weak lessons, wrong Vietnamese, unfair feedback and confusing screens, without changing anything the user hasn't approved.

## Use

In Claude Code, opened in a checkout that has this branch's files:

    /improve-trainer                  10 lessons, not yet checked ones first, from both courses in turn
    /improve-trainer dental 1-10      these lessons of one course

1. The walker plays the lessons, the tester reads the results.
2. The user gets one ranked list of problems and answers with the numbers to fix.
3. Approved fixes are made and tested, and the result is shown.
4. Merging and publishing are each done only after a yes.

## Parts

| File | Job |
|---|---|
| `tests/browser.mjs` | Starts headless Edge with the fake voice, microphone and services. Moved out of `tests/ui_smoke.mjs`, which then uses it; its checks stay the same. |
| `tools/walk.mjs` | Plays lessons and writes down what the learner sees. No opinions. |
| `tools/findings.mjs` | Chooses the next lessons, and adds and updates findings. Pure functions plus a small command line. |
| `review/findings.json` | What was checked and found. Committed, so it is kept between runs. |
| `.claude/agents/trainer-tester.md` | The tester. Its tools are Read, Grep and Glob only, so it cannot change the app. |
| `.claude/skills/improve-trainer/SKILL.md` | The command: runs the steps in order, asks for approval, makes the fixes. |

`.claude/` is at the top of the repository; the other paths are in `speaking_trainer/`.

## Walker

`node tools/walk.mjs --course dental --lessons 1-10 --out <folder>`

The learner follows from the course:

| Course | Learner | Screen |
|---|---|---|
| dental | Beginner, works at a clinic, Vietnamese shown | 430 × 932 (phone) |
| work | Engineer, Vietnamese hidden until revealed | 1280 × 900 (PC) |

Every spoken item gets a typical mistake first and then the right answer. The first item of each step also gets silence, before those two. Free talk gets silence and then its sample answer.

The mistake is worked out the same way each time:

- Word pair: the other word of the pair (*car* for *card*).
- Sentence: the first word that occurs in the course's word pairs is replaced by its partner. If there is none, the last word that isn't a function word is left out.
- Single word: its partner, else a different word of the lesson.

Output, in a temporary folder and never committed:

- One text file a lesson, such as `dental-1.txt`: for each item its step, target, cue and Vietnamese, then for each answer what was said, the feedback shown and the score; also page errors. `walk-dental.json` has the same as data.
- A screenshot of the first item of each step, after the mistake, and of the summary page.

Up to three browsers play lessons at the same time, each with its own storage.

A lesson that gets stuck is recorded with its error, and the walker goes on with the next one. It exits with 1 only if no lesson could be played.

## Tester

It gets the folder, the lesson numbers and the findings already known. It checks:

1. **English**: natural, correct, right for the level and the job.
2. **Vietnamese**: means the same, sounds natural, right term for the trade.
3. **Feedback**: a right answer passes, a mistake is caught, the advice helps with that mistake.
4. **Screens**: nothing cut off, overlapping or unclear at that size.
5. **Errors**: page errors and stuck lessons.

Each finding has a course, lesson, item, kind (one of the five), severity, quoted proof, the problem in one sentence and a proposed fix. Severity is *high* (teaches something wrong, or blocks the learner), *medium* (confuses) or *low* (polish). Without proof from the walk or the lesson files it isn't a finding. Finding nothing is a valid result. At most 15 a run, most severe first.

Vietnamese findings are marked "please confirm": the user and his wife know the terms best.

## Findings file

    { "v": 1,
      "checked":  { "dental": { "1": { "date": "2026-12-20", "content": "<hash>" } }, "work": {} },
      "findings": [ { "id": 1, "course": "dental", "lesson": 1, "item": "…", "kind": "vietnamese", "severity": "high",
                      "proof": "…", "problem": "…", "fix": "…", "status": "open", "found": "2026-12-20" } ] }

- `status` is `open`, `fixed` or `rejected`. Findings the user doesn't choose stay `open`, and are listed again on request, not on every run. Those the user turns down are `rejected` and never reported again.
- `content` is a hash of the lesson's English, its Vietnamese, its grammar and its warm-up. A lesson whose content changed counts as not checked.
- Next lessons: those not checked first, then those checked longest ago. Without a course given, the two courses take turns, so a run has five of each.
- The repository is public: the file never contains names, recordings or learners' progress.

## Fixing

- The command works in a worktree of its own, on a new branch from the latest `origin/main`, because another session may be editing the trainer.
- A code problem gets a failing test first. A change to a lesson also updates its Vietnamese and, for new words, the phonetic spelling and pictures; the existing tests report what is missing.
- Lesson numbers never change, since stored progress refers to them.
- Then `tests/run_tests.mjs`, `tests/ui_smoke.mjs` and a new walk of the changed lessons must pass. A fix that fails is taken back out, stays `open`, and the user is told.
- One commit per run, with the updated findings file.
- Publishing uses `tools/publish.mjs` from a clean checkout of `origin/main`, after the merge.

## Limits

- The speech is fake. The agent can't judge the learners' voices, the model voice, the sound scores from Azure, or Safari on a real iPhone.
- "Fair feedback" means the app's comparison of words, given what the recogniser heard.
- The first version covers lessons only: not the Listening calls, Vocabulary, Rewards or Settings.

## Tests

- `tests/test_findings.mjs`: choice of lessons, hash changes, taking turns, rejected findings stay away, wrong input is refused.
- `tests/test_walk.mjs`: the mistake for each kind of item, reading `1-10` and `3,5`.
- `tests/ui_smoke.mjs` passes as before after the browser part is moved out.
- One real walk of lesson 1 of each course.
- The tester is tried on a copy with three planted problems: a wrong translation, an unnatural sentence and a page error. It must find all three.
