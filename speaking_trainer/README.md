# Speaking trainer

Fifteen minutes of spoken work English a day: one sound, six sentences, a role-play, a free talk and a review of the words you missed. 60 lessons about embedded and automotive work, meetings, travel and everyday office life, with pronunciation tips for Vietnamese speakers.

## Start

Double-click `start.cmd`. It opens the trainer in Microsoft Edge; keep the black window open while you practise. The first time, allow the microphone. You need Node.js, internet and headphones (so the microphone doesn't pick up the model voice).

## On a phone

Open <https://thesipham1401.github.io/emde/> in Chrome (Android) or Safari (iPhone) and allow the microphone. Differences from the PC:

- A phone can't record while it recognises speech, so **Compare** plays the voice and then asks you to say it once more.
- Free talk shows the transcript, but can't play your answer.
- If you add the page to the home screen of an iPhone, switch off "Open as Web App": speech recognition may be missing there.

## Rewards

- **Streak freezes**: every 7 days you practise earn a freeze, up to 2. A missed day uses one by itself, so the streak goes on; the calendar shows that day striped.
- **XP and ranks**: a session gives 10 XP, a tenth of its score, and 5 more for the first session of the day. Rank 2 needs 100 XP, each further rank 50 more than the last.
- **Badges**: streaks of 3 to 100 days, 1, 10 and 50 sessions, a session at 90%, each level complete, 25 and 100 words mastered. The **Rewards** tab shows them all, with the date earned or what is left.
- **Weekly goal**: days practised this week against a goal of 3 to 7 days (Settings, 5 by default).

After a session the summary shows the XP earned and anything new, with confetti for a new badge, rank or weekly goal (none when the device asks for reduced motion). All of it is worked out from your progress, so it syncs with it and counts your earlier sessions too.

## Several people, each on their own

Add `?who=` and a name to the address, such as `…/emde/?who=Lan` or `…/emde/?course=dental&who=Vợ`. Each name keeps its own progress, settings, course choice and syncing, even on a shared device; the name shows next to the app's name. Save each person's link as a bookmark or on the Home Screen. Settings, **Learn separately**, makes the link for a name.

The address without a name keeps the progress it always had. On a person's page, if their progress is still empty, Settings offers to move the progress saved here without a name to them, once. Google or GitHub syncing is set up again on the person's page; each person syncs to a file of their own.

## One progress on all devices

In Settings, **Use on several devices** shares your sessions, streak and weak words between devices.

### With Google (Gmail)

Select **Sign in with Google** and choose your account; do the same with the same account on each device. Progress goes to a file in the hidden app folder of your own Google Drive (`appDataFolder`): the app can see only its own file there, not your email or your other files, and the file isn't listed among your files in Drive (it is a few kilobytes).

- Google's sign-in lasts about an hour. After that the app keeps working and saving on the device, and the Today page shows **Sign in with Google**: one tap, usually without choosing the account again, and it syncs.
- Each Google account and each course has its own file, so two people on two accounts never mix their progress.
- **Sign out on this device** forgets the account here; the progress stays on the device and in Drive.

This needs the app's own OAuth client ID in `app/drive.js` (`CLIENT_ID`); while it is empty, only GitHub is offered. To make one, with your Google account:

1. Open [console.cloud.google.com](https://console.cloud.google.com), create a project (any name, such as "Speaking trainer").
2. **APIs & Services → Library**: enable **Google Drive API**.
3. **Google Auth Platform** (or **OAuth consent screen**): app name "Speaking trainer", your email as support and developer contact, audience **External**. Under **Data access**, add the scope `.../auth/drive.appdata`. Under **Audience → Test users**, add every Gmail address that will use the app (up to 100).
4. **Clients → Create client**: type **Web application**. Authorized JavaScript origins: `https://thesipham1401.github.io` and `http://127.0.0.1:5178` (no path, no slash at the end). No redirect URI is needed.
5. Copy the client ID (it ends in `.apps.googleusercontent.com`) into `CLIENT_ID` in `app/drive.js` and publish. The client ID is not a secret; there is no client secret in this app.

While the app is in testing, Google shows "Google hasn't verified this app" at sign-in: select **Continue**. Only the test users can sign in.

### With GitHub

Under **Another way: a secret gist in GitHub** (or directly, when Google isn't set up):

1. Create a code with the link there. It only needs the Gists permission, "Read and write".
2. Paste it in Settings and select Connect. Do the same with the same code on the other device.

The app syncs when it opens and after each session. Both devices' work is merged, never overwritten: each session is kept once, and for each word the latest attempt counts. An unfinished session and the settings stay on their device. A secret gist isn't listed anywhere, but anyone with its link can read it. The code is kept in the browser and sent only to GitHub; if you lose a device, delete the code on GitHub.

## Use

Listen, press **R** to record, and stop talking: the recording ends by itself. Each word is then marked as clear, misheard (with what the app heard) or not heard. Press **C** to hear the model voice followed by yourself.

| Key | Action |
|---|---|
| R | Record, stop |
| L, S | Listen, listen slowly |
| P | Play me (only your last recording, PC) |
| C | Compare |
| V | Reveal, hide the Vietnamese meaning |
| N, B | Next, back |
| M | Mirror on, off (warm-up and Sounds) |

**Grammar**, after Repeat after me, in both courses: one pattern a lesson that fits its topic and level (*I work in / on / as* and *Could you help me …?* at level 1, *might be*, passives and *It would be better if you …* at level 2, *even though*, *as long as* and *If I had more time, I would …* at level 3). You see the pattern, a short explanation in Vietnamese and an example, then four cues: say the whole sentence with the pattern. **Show English** (key A) shows it at once.

Missed words come back the next day, then after 2 and 5 days, until you have said them well three times. A session counts for your streak when you have tried at least 5 items. You can stop and continue later the same day.

## Levels

Choose a level under **Lessons**: 1 Basic (everyday situations, familiar words), 2 Intermediate (explaining, discussing, technical words) or 3 Advanced (arguing, negotiating, persuading). **Today** picks the next new lesson of that level, and goes on to the next level when one is done. You can change it at any time; nothing you have done is lost. The choice is kept on each device. Sentences have about 8 words in levels 1 and 2, and 12 in level 3. The levels are our own estimate, not an official scale.

## Dental English (a second course)

A course for a beginner who works with foreign patients at a dental clinic. Open <https://thesipham1401.github.io/emde/?course=dental>, or `http://127.0.0.1:5178/?course=dental` on the PC. The phone remembers the choice, so later the plain address opens it too, and `?course=work` goes back to the work course.

On an iPhone: open the link in Safari, allow the microphone, then select **Share → Add to Home Screen**. The icon is called *Dental English*. Switch off *Open as Web App* when adding it, or speech recognition may be missing.

No voice, or the app doesn't hear her? **Settings → Sound and microphone check** tests the voice and the microphone on that phone and says, in English and Vietnamese, what to change: silent mode, Dictation, the microphone permission, or opening the link in Safari.

- 37 lessons. Level 1, *Front desk* (1–15): greeting, booking, times, prices, paying, the phone. Level 2, *Consulting and aftercare* (16–30): cleaning, fillings, crowns, implants, braces, whitening, veneers, root canals, packages, aftercare, follow-up calls, complaints. Level 3, *Implants and crowns* (31–37): asking about the teeth and the patient's health, explaining a scan, choosing an implant, choosing porcelain crowns, implant or bridge, and answering a patient who is not sure. The prices in the lessons are examples.
- In every role-play the other person is a patient, and you answer as the clinic staff.
- Level 1 has **Say it in English** instead of a free talk: you see the Vietnamese, say the English from memory, and then see the sentence with each word marked. **Show English** (key A) shows it at once.
- **Grammar** (as in the work course): one pattern a lesson that fits its topic (*Please* + verb, *at / on / in*, *Does it hurt when you …?*, *should*, *Have you ever …?* …). You see the pattern with a short explanation in Vietnamese and an example, then four times a cue such as *drink something cold*: say the whole sentence with the pattern. The sentence shows, marked, after your try; **Show English** (key A) shows it at once. A lesson begun before this step came keeps its old steps.
- **Listening** tab: 12 phone calls to the clinic in 3 levels. Listen to the call (key P, or Slowly with S) without seeing the text, fill in the booking form (name, day, time, problem, and the phone number in level 3), then select **Check** (key K) to see what was right and read the call with its Vietnamese. It also has 8 **implant consultations** (13–20): a patient asks about an implant, and you fill in a consultation note with the tooth, the worry, the choice, the price, the time needed and the next step. The best score of each call is kept and synced.
- The Vietnamese meaning is shown from the start. **Hide meaning** (key V) hides it.
- Progress, streak, words and syncing are kept apart from the work course: a separate gist file, `speaking-trainer-dental.json`. The Azure key is shared by both courses on a device.
- The translations of dental words are our own. Check them against the words used at your clinic.

## Vietnamese meaning

The meaning is hidden so that you listen and think in English first. Select **Reveal meaning** (key V) to see it; the next item starts hidden again. It covers words, sentences, the role-play, the free talk question with its hints, and the sample answer.

Select any single word, also in the role-play and the sample answer, to hear it and see its own meaning. Words that can be shown have a picture: an emoji of your device, or a drawing for technical words. Words like *because* have none.

## Vocabulary review

**Vocabulary** asks the other way round: you see the Vietnamese meaning, a picture if there is one, and a sentence with a gap, and say the English word. Press R to answer, H for the first letter, or A for the answer; then decide yourself with K (I knew it) or F (I forgot).

A round has up to 10 words: first the ones that are due, then new ones from the lessons you have done. A known word comes back after 3, 7, 16, 35 and 90 days, a forgotten one the next day. Rounds don't count for the streak. The words are shared between your devices like the rest of your progress.

## Phonetic spelling

Each word has its American pronunciation under it, like /tekst/. `ˈ` stands before the stressed part. Inside a sentence, small words show their light form: *to* is /tə/, *for* is /fər/. You can hide it in Settings.

## Mouth shapes

A face beside each item moves its lips, teeth and tongue with the voice when you select **Listen** or **Slowly** (slower too), and shows the sound it is making, like /eɪ/. Select a word and its card has a small face of its own, with **▶ Again** and **Slowly**. The face is drawn from the phonetic spelling, about 19 mouth shapes; its timing follows the words the voice reports and is close, not exact. **Settings → Show a face that moves its mouth with the voice** turns it off.


The warm-up shows how to place tongue, teeth and lips for each word, next to the sound it is often confused with. **Sounds** lists all 18 shapes, each with an example to hear. 

**Turn on mirror** (key M) shows your webcam next to the model shape, so you can copy it. The camera is only on while you see the picture, and nothing is recorded or sent.

## A score for every sound (optional)

The browser only reports words. To score each sound, the app can use Azure Speech from Microsoft with your own key:

1. Create a Speech resource in the [Azure portal](https://portal.azure.com/#create/Microsoft.CognitiveServicesSpeechServices) with the pricing tier **Free F0**. Azure may ask for a card when you sign up.
2. Open it, go to Keys and Endpoint, and copy KEY 1 and the Location/Region.
3. In the trainer, open Settings, **Score every sound**, enter both and select Turn on. Do this on each device.

After each recording you then see every sound with a score from 0 to 100: from 80 it counts as good, below 60 as weak (our own limits). The weakest sound opens with a tip and, if there is one, its mouth shape; select another sound to see that one. On a phone, use **Check sounds** (it replaces Compare). Free talk and the vocabulary review aren't scored by sound, and the scores don't change which words come back.

If the browser's speech recognition doesn't work (Brave never has it, and Edge's service sometimes fails), Azure also decides which words were clear. Recording then doesn't stop by itself: press R again. Free talk and the spoken vocabulary answers still need a browser with speech recognition.

The free tier has 5 hours of speech recognition a month. Microsoft's documentation doesn't say clearly that sound scoring counts towards these hours, so look at the usage and cost pages in Azure after the first days. The app sends only the practice recordings, at most 20 seconds each.

## What the feedback can and can't tell you

The app checks which words Edge's speech recogniser understood. Without the optional scoring above, it doesn't measure single sounds; it never measures stress or melody. The recogniser also guesses from context, so it can accept a weak sound in a sentence or mishear a short word on its own. Trust **Compare** for the details.

## Your data

- Progress stays in the browser, separately for `http://127.0.0.1:5178` and the web address. Clearing browsing data deletes it: use Settings, Download backup.
- While you record, the browser sends the sound to its speech service: Microsoft for Edge, Google for Chrome, Apple for Safari. The app never saves recordings.
- With **Sign in with Google**, progress (sessions, scores, words; not the settings) is also in your Google Drive. The sign-in token stays in the browser and is sent only to Google.
- With **Score every sound** on, recordings and the text you read also go to your Azure resource. The key stays in the browser: it is not in backups or in the gist. If you lose a device, make a new key in Azure.

## For developers

    node tests/run_tests.mjs        # scoring, schedule, storage, lessons, syncing (fake GitHub and Google), server
    node tests/ui_smoke.mjs         # a whole session in headless Edge, with fake speech
    node tools/publish.mjs          # put the current version on the web (gh-pages branch)

### Finding and fixing weak spots: /improve-trainer

In Claude Code, opened in a checkout with these files, type `/improve-trainer`, or for example `/improve-trainer dental 1-10`. It plays the lessons like a learner (`tools/walk.mjs`), has a read-only tester agent read the result, and shows a ranked list of problems. It fixes only the ones you choose, and merges and publishes only after a yes. What was checked, found, fixed and rejected is kept in `review/findings.json`:

    node tools/findings.mjs list    # problems still open

The speech is fake, so it can't judge voices, sound scores or a real iPhone. Confirm its Vietnamese suggestions yourself.

After changing lessons, update the meanings in `app/vi.js` (the tests report what is missing), add pictures in `app/pictures.js` and run `node tools/make_ipa.mjs path/to/cmudict.dict` to update the phonetic spelling (from [CMUdict](https://github.com/cmusphinx/cmudict), licence in `licenses/`).

Lessons are in `app/lessons.js`; the design is in `docs/`.
