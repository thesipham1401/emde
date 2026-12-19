# Rewards: streak freezes, XP and ranks, badges, weekly goal

Agreed with the user on 2026-12-19. Goal: more reasons to practise every day, for both learners.

## Principle

Everything is worked out from the progress the app already keeps (`history`, `mastered`, `gone`), in `app/rewards.js`, a module of pure functions. Nothing new is stored, except the weekly goal in the device's settings. So rewards sync with the progress (Google Drive or GitHub), count past sessions, and belong to each course and each person (`?who=`).

## Streak freezes

- One freeze for every 7 days practised; at most 2 held.
- A missed day uses a freeze by itself and the streak goes on; that day shows as frozen in the calendar. Today, not yet practised, is never a missed day.
- The streak shown everywhere is this one.

## XP and ranks

- A session gives 10 XP, plus a tenth of its score (80% gives 8), plus 5 for the first session of a day.
- Ranks, named Rank so as not to mix with lesson levels: Rank 2 needs 100 XP more than Rank 1, and each further rank 50 XP more than the one before (100, 150, 200…).

## Badges

Streak 3, 7, 14, 30, 60, 100 days; sessions 1, 10, 50; a session of 90% or more; every lesson of level 1, 2, 3 done; 25 and 100 words mastered. Each has the date it was earned, or what is left.

## Weekly goal

Days practised this week (Monday to Sunday) against a goal of 3 to 7 days, 5 by default, set in Settings.

## Where it shows

- Today: streak with freezes held, weekly goal ring, rank and XP bar.
- A new tab, Rewards: rank, streak, weekly goal, all badges (earned with date, the others faded with what is left).
- After a session: XP earned, rank bar, new badges, a freeze earned, the weekly goal reached; confetti for a new badge, rank or goal, off when the device asks for reduced motion. A badge is celebrated once, in the session that earned it.

## Not included

Comparing the two learners: each keeps their progress in their own Drive.

## Tests

Unit tests for the streak with freezes (one day missed, two days missed, no freeze left, today not yet practised), XP, ranks, badge dates and the weekly goal; a step in the UI smoke test.
