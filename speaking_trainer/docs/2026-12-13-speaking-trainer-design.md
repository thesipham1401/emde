# Speaking trainer: design

Approved 2026-12-13. Daily 15-minute practice of spoken work English on a Windows PC, for a Vietnamese-speaking embedded engineer.

## Speech

Edge's built-in services: `speechSynthesis` for the model voice, `SpeechRecognition` for feedback (needs internet; audio goes to Microsoft), `MediaRecorder` for hearing yourself. Feedback is per word, not per sound: the recogniser guesses likely words and can forgive an accent, so every item also offers "Compare" (model voice, then your recording). Scoring only takes text.

Optional: a score per sound from Azure pronunciation assessment, with the learner's own key. The recording is converted to 16 kHz WAV in the browser and sent by REST with the expected text. It adds to the word feedback and never replaces it, so the app works the same without a key. On a phone it uses the separate recording of Compare. The REST documentation doesn't list the IPA option, so `phones.js` also understands Azure's letter codes. Chosen over a phoneme model in the browser (200 to 350 MB, slow on phones, own scoring needed).

## Session

| Step | Minutes | Content |
|---|---|---|
| Warm-up | 3 | One sound: 4 minimal pairs (both words) and a phrase |
| Repeat after me | 5 | 6 work sentences |
| Role-play | 4 | 4 exchanges; the app plays the other person |
| Free talk | 2 | One question; transcript, words per minute, fillers, sample answer |
| Review | 1 | Weak words: due from earlier days, then today's. At most 8 |

A session can be resumed on the same day. It counts for the streak when at least 5 items were attempted.

## Rules

- A missed content word becomes weak and is due the next day. Said well on a due day, it returns after 2, then 5 days, then is mastered. A miss starts it again. Function words (a, the, of) are never added.
- 60 lessons in three levels. Today takes the new lessons of the chosen level in order, then those of the level above. After that, the lesson of the level holding most weak words, leaving out the last 7 done.
- A streak runs up to today, or yesterday if today is not done yet.

## Parts

| File | Job |
|---|---|
| `server.mjs`, `start.cmd` | Serve `app/` on 127.0.0.1:5178 only, open Edge |
| `app/score.js` | Compare target and heard text; fluency |
| `app/schedule.js` | Weak words, streak, lesson choice, session items |
| `app/store.js` | Load, save, export, import |
| `app/lessons.js` | 15 sounds, 60 lessons |
| `app/vi.js` | Vietnamese meaning of every practised text and word, found by the English text; hidden until asked for |
| `app/vocab.js` | Vocabulary review: word list from the lessons, rounds, return dates, checking an answer |
| `app/pictures.js` | Emoji or drawing for words that can be shown; seen with the meaning, so it doesn't give it away |
| `app/mouth.js` | 18 mouth drawings (side and front view), chosen per word by `shapes` in the lessons |
| `app/ipa.js`, `ipa-data.js`, `tools/make_ipa.mjs` | Phonetic spelling per word, generated from CMUdict; light forms inside sentences |
| `app/assess.js` | Optional score per sound: Azure key, WAV conversion, request, reading the answer |
| `app/phones.js` | Every sound with example and tip; other spellings of it |
| `app/mirror.js` | Webcam as a mirror beside the mouth drawings; released when no drawing is shown |
| `app/sync.js` | Merges the progress of several devices and shares it through a secret gist |
| `app/speech.js` | Voice, recogniser, recorder |
| `app/ui.js`, `style.css`, `index.html` | Screens |

## When something fails

No microphone, no internet or no recogniser: say what happened, and offer listening, recording where possible, and rating yourself. Self-ratings count as attempts but not towards the score.

## Not included

Accounts of our own, AI conversation, reminders.
