# Dental course: a grammar step

User asked (2026-12-19) to add grammar. Choices: a step in every lesson (not a tab), the dental course only, practised by swapping words into a pattern.

- `app/dental-grammar.js`: 37 patterns, one per lesson in order, each with a name, a Vietnamese explanation, a frame with one gap `___`, a model and four drills. A drill is a cue plus the Vietnamese of the whole sentence; the sentence is the frame with the cue in the gap.
- Lessons get `grammar`; `sessionItems` puts four items `{ step: 'grammar', kind: 'line', text, cue, hide: true }` after Repeat. They are judged like Say it in English.
- The screen shows the pattern (name, Vietnamese, frame, example with Hear it), then "Use <cue>" with the Vietnamese, and the sentence only after a try or Show English.
- A session begun before this change has no `grammar: true` and keeps its old items, so its saved place still fits.
- Syllabus: level 1 requests, questions and prepositions (Please, Can I have your, Would you like, at/on/in, How about, is -ing, Do you, Does it hurt when you, How long have you had, a/an, by card/in cash, Could you, next to/opposite, Here is your, See you); level 2 going to, plurals, will, It takes, can, Do not, comparatives, may, If, need to + in, should, how often, Did you, I will, I am sorry + past; level 3 Have you ever, Are you taking any, This scan shows, superlatives, because, Would you prefer A or B, Take your time to.
- Tests: `test_dental` (shape, frame filled, short, no digits or contractions, never a lesson line, Vietnamese for each, every word has a meaning), `test_schedule`, `test_ipa`, and the UI smoke test.

## The work course too

User asked (2026-12-19) for grammar in the work course as well. `app/work-grammar.js` has 60 patterns in lesson order (index = id - 1), chosen by each lesson's level (levels are mixed in lessons 1-45): basic for level 1, explaining and discussing for level 2, arguing and persuading for level 3. Both files build patterns with `g` from `app/grammar.js`. `tests/test_grammar.mjs` checks both courses.
