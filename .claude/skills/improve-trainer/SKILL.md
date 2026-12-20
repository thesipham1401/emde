---
name: improve-trainer
description: Tests the speaking trainer (speaking_trainer/) as a learner would, lists the problems it finds, and fixes the ones the user approves. Use when the user types /improve-trainer, or asks to test, review or upgrade the English learning app or its lessons.
---

# Improve the speaking trainer

Arguments: nothing (10 lessons, both courses), a course (`dental` or `work`), or a course and lessons (`dental 1-10`).

Design: `speaking_trainer/docs/2026-12-20-improve-trainer-design.md`. Nothing in the app changes before the user has chosen what to fix.

## 1. A clean place to work

Another session may be editing the trainer, so never work in an existing checkout.

1. `git fetch origin`. Look for unmerged branches: `git branch -a --no-merged origin/main --list '*improve/*'`. If there is one, its findings are missing from main: ask the user whether to continue there.
2. Otherwise `git worktree add -b improve/<date> .claude/worktrees/improve-<date> origin/main`, from the top of the repository; add `-2` and so on if the name is taken.

Run everything below in that worktree's `speaking_trainer/`.

## 2. Walk

1. `node tools/findings.mjs next [course] [lessons]` prints the lessons, one line per course.
2. Into one new, empty temporary folder: `node tools/walk.mjs --course <course> --lessons <lessons> --out <folder>`. Both courses can run at the same time, with `--jobs 2` each.

If it says a lesson got stuck, that is something for the tester, not a reason to stop. If no browser starts, stop and tell the user.

## 3. Test

Run the `trainer-tester` agent once per course, at the same time. Give each one the folder, the course and lessons, the path of `speaking_trainer/`, the output of `node tools/findings.mjs known <course> <lessons>`, and its limit: 15 findings, or 7 each with two courses.

If that agent type isn't available, use a general-purpose agent, tell it to follow `.claude/agents/trainer-tester.md` of the worktree and to change no files, and check `git status` afterwards.

The agent may write some text around its JSON list: use only the list.

Then check every finding yourself: open the quoted place. Drop it if the quote isn't there or the point is wrong. Put the rest in one JSON file in the temporary folder, then `node tools/findings.mjs add <file>` and `node tools/findings.mjs checked <course> <lessons>`.

## 4. Ask

Show the list as `add` printed it, shortened: number, severity, lesson, the problem, the fix. Mark Vietnamese ones "please confirm". Say how many you dropped and why. Ask which numbers to fix and which to reject. Stop and wait for the answer.

With nothing found, say so, commit the findings file and go to step 6.

## 5. Fix

- `node tools/findings.mjs set <numbers> rejected` for the ones turned down. Those not mentioned stay open.
- A code problem: write a failing test first. Use the test-driven-development skill if it is there.
- Lessons: never change a lesson's number or the order of lessons, since stored progress refers to them. Change the Vietnamese with the English (`app/vi.js`, `app/dental-vi.js`; grammar holds both). New words also need a meaning, phonetic spelling (`tools/make_ipa.mjs`, see the README) and perhaps a picture; the tests say what is missing.
- Then, at the same time: `node tests/run_tests.mjs`, `node tests/ui_smoke.mjs`, and a new walk of the changed lessons into a new folder. Read the walk at the changed places.
- If a fix fails, take that fix out again, leave it open and tell the user.
- `node tools/findings.mjs set <numbers> fixed`, then one commit with the fixes and `review/findings.json`.

`review/findings.json` is public: no names, no recordings, no learner's progress.

## 6. Hand over

Show what changed, before and after, and the test results. Ask whether to merge into main and push, and whether to publish to the website. Each needs its own yes.

- Merge: in a temporary detached worktree at a freshly fetched `origin/main`, `git merge --no-ff` the branch, run the tests again, `git push origin HEAD:main`.
- Publish: in that same clean worktree, `node tools/publish.mjs`. Then wait a few minutes for the website to update, and run the smoke test against it with `SITE=<address in the README>`.

Remove only the worktrees you made, when their work is merged.
