// Screens: today, practice, summary, lessons, settings.
import { LESSONS, LEVELS, SOUNDS } from './lessons.js';
import { COURSE, COURSE_INFO, PERSON, personLink, pickPerson, storageKey } from './course.js';
import { createMirror } from './mirror.js';
import { SHAPES, frontView, shapesFor, sideView } from './mouth.js';
import { animate, faceSvg } from './face.js';
import { transcribe } from './ipa.js';
import { score, pairResult, fluency, isFunctionWord, cleanWord, written } from './score.js';
import { addDays, dateKey, dueWords, finishSession, levelLesson, newState, recordWord, reviewWords, sessionItems, warmSet } from './schedule.js';
import { load, parseBackup, save } from './store.js';
import { meaning } from './vi.js';
import { picture } from './pictures.js';
import { gap, judgeRecall, recordRecall, round, vocabStats } from './vocab.js';
import { createSync, merge } from './sync.js';
import { createDriveSync, loadGoogle } from './drive.js';
import { createAssess, toWav, wordsFrom, worst } from './assess.js';
import { phone } from './phones.js';
import { CALLS } from './dental-calls.js';
import { FIELDS, shown, check, recordListen } from './listen.js';
import { isBrave, isPhone, langTag } from './device.js';
import { canRecognise, englishVoices, hush, onVoices, playTake, speak, startRecording, startTake, testHearing, testVoice, events } from './speech.js';
import { advice, heardResult, iosVersion, voiceResult } from './check.js';
import { iconFor } from './icons.js';
import { badges, rankOf, streakInfo, totalXp, weekProgress } from './rewards.js';

const $ = id => document.getElementById(id);
const APP_NAME = COURSE_INFO.name + (PERSON ? ` · ${PERSON}` : '');
// h('p.note', {onclick}, 'text', child): strings always become text nodes, never markup.
function h(tag, props, ...children) {
  if (props instanceof Node || typeof props !== 'object' || Array.isArray(props) || props === null) { children.unshift(props); props = {}; }
  const [name, ...classes] = tag.split('.'), el = document.createElement(name);
  if (classes.length) el.className = classes.join(' ');
  for (const [k, v] of Object.entries(props)) if (k.startsWith('on') || k in el && k !== 'list') el[k] = v; else if (v !== null && v !== undefined) el.setAttribute(k, v);
  el.append(...children.flat(Infinity).filter(c => c !== null && c !== undefined && c !== false));
  return el;
}
// A button with its icon, its label and its key. Next has its arrow after the label.
function btn(id, key, text, props = {}) {
  const icon = iconFor(id);
  return h('button', { type: 'button', id, 'aria-keyshortcuts': key, ...props }, id !== 'next' && icon, h('span.label', text), id === 'next' && icon, h('kbd', { 'aria-hidden': 'true' }, key));
}
const mirror = createMirror(h, iconFor);
const say = text => { $('live').textContent = text; };
const plural = (n, one, many = one + 's') => `${n} ${n === 1 ? one : many}`;

let state = load(), view = 'today', saved = true;
const today = () => dateKey(new Date());
const keep = () => { saved = save(state); };
const lessonOf = id => LESSONS[id - 1];
const level = () => LEVELS.some(([n]) => n === state.settings.level) ? state.settings.level : 1;

const STEPS = [
  { id: 'warm', name: 'Warm-up', min: 3 }, { id: 'repeat', name: 'Repeat after me', min: 5 }, { id: 'grammar', name: 'Grammar', min: 2 }, { id: 'role', name: 'Role-play', min: 4 },
  { id: 'say', name: 'Say it in English', min: 2 }, { id: 'talk', name: 'Free talk', min: 2 }, { id: 'review', name: 'Review', min: 1 },
];
// A lesson has either Say it in English (from the Vietnamese, without the text) or a free talk.
// grammar: false for a session begun before lessons had a grammar step.
const stepsOf = (lesson, grammar = true) => STEPS.filter(s => s.id === 'say' ? lesson.recall : s.id === 'talk' ? lesson.talk : s.id === 'grammar' ? grammar && lesson.grammar : true);

/* ---------- sync ---------- */
const sync = createSync({
  getState: () => state,
  apply: changes => { Object.assign(state, changes); keep(); if (view === 'today' || view === 'lessons' || (view === 'vocab' && !quiz) || (view === 'listen' && !listening)) render(); },
  onStatus: () => { const old = $('sync'); if (old) old.replaceWith(syncSection()); },
});
const drive = createDriveSync({
  getState: () => state,
  apply: changes => { Object.assign(state, changes); keep(); if (view === 'today' || view === 'lessons' || (view === 'vocab' && !quiz) || (view === 'listen' && !listening)) render(); },
  onStatus: () => { const old = $('google'); if (old) old.replaceWith(googleSection()); if (view === 'today' && Boolean($('gBanner')) !== askGoogle()) render(); },
});
if (drive.offered()) loadGoogle();
const syncAll = () => Promise.all([sync.run(), drive.run()]);
const anySync = () => sync.status().connected || drive.status().connected;
const askGoogle = () => { const d = drive.status(); return d.connected && !d.busy && ['signin', 'allow'].includes(d.problem?.kind); };
const NEW_CODE = `https://github.com/settings/personal-access-tokens/new?${new URLSearchParams({ name: 'Speaking trainer', description: 'Syncs speaking practice between my devices', expires_in: 366, gists: 'write' })}`;
const ago = t => { const m = Math.round((Date.now() - t) / 60000); return m < 1 ? 'just now' : m < 60 ? `${plural(m, 'minute')} ago` : m < 1440 ? `${plural(Math.round(m / 60), 'hour')} ago` : `${plural(Math.round(m / 1440), 'day')} ago`; };

// Signing in with Google: the progress goes to a hidden folder of the learner's own Drive.
function googleSection() {
  if (!drive.offered()) return null;
  const s = drive.status(), signIn = label => h('button', { type: 'button', id: 'gSignIn', disabled: s.busy, onclick: () => drive.signIn() }, label);
  return h('div.field', { id: 'google' }, h('h2', 'Use on several devices'),
    h('p.note', s.connected ? `Signed in with Google as ${s.email}. Progress is kept in your own Google Drive, each time you open the app and after each session.` : 'Sign in with your Google account (Gmail) to keep your streak, scores and words in your own Google Drive, and use them on your PC and your phone.'),
    !s.connected && h('div.row', signIn('Sign in with Google')),
    !s.connected && h('p.note', 'The app can see only its own file, in a hidden folder of your Drive: not your email or your other files. Sign in with the same account on each device.'),
    h('p', { role: 'status', className: s.problem && !s.busy ? 'sync-problem' : 'note' }, s.busy ? 'Syncing…' : s.problem ? s.problem.text : s.connected ? `Last synced: ${ago(s.last)}.` : ''),
    s.connected && h('div.row', drive.needsSignIn() || s.problem?.kind === 'allow' ? signIn('Sign in with Google') : h('button', { type: 'button', id: 'gSyncNow', disabled: s.busy, onclick: () => drive.run() }, 'Sync now'),
      h('button', { type: 'button', id: 'gSignOut', onclick: () => drive.signOut() }, 'Sign out on this device')));
}

function syncSection() {
  const s = sync.status(), typed = $('token')?.value ?? '', ask = !s.connected || s.problem?.kind === 'auth';
  const token = ask && h('input', { type: 'password', id: 'token', autocomplete: 'off', placeholder: 'github_pat_…', value: s.busy || s.problem ? typed : '' });
  const other = drive.offered(), heading = other ? h('summary', 'Another way: a secret gist in GitHub') : h('h2', 'Use on several devices');
  return h(other ? 'details.field' : 'div.field', { id: 'sync', ...other && { open: s.connected || Boolean(s.problem) || $('sync')?.open === true } }, heading,
    h('p.note', s.connected ? 'Progress is shared through a secret gist in your GitHub account, each time you open the app and after each session.' : 'Share your streak, scores and words between your PC and your phone through your own GitHub account.'),
    ask && h('ol.howto', h('li', h('a', { href: NEW_CODE, target: '_blank', rel: 'noreferrer' }, 'Create a code on GitHub'), '. The page is filled in for you: check that Gists is set to “Read and write”, select Generate token, and copy the code.'), h('li', 'Paste it here and select Connect.'), h('li', 'Open this page on your other device and enter the same code.')),
    ask && h('form.row', { onsubmit: e => { e.preventDefault(); sync.connect(token.value); } }, h('label.visually-hidden', { htmlFor: 'token' }, 'GitHub code'), token, h('button', { id: 'connect', disabled: s.busy }, 'Connect')),
    ask && h('p.note', 'The code is like a password: enter it only on your own devices. It’s kept in this browser and sent only to GitHub.'),
    h('p', { role: 'status', className: s.problem && !s.busy ? 'sync-problem' : 'note' }, s.busy ? 'Syncing…' : s.problem ? s.problem.text : s.connected ? `Last synced: ${ago(s.last)}.` : ''),
    s.connected && h('div.row', h('button', { type: 'button', id: 'syncNow', disabled: s.busy, onclick: () => sync.run() }, 'Sync now'), h('button', { type: 'button', id: 'disconnect', onclick: () => sync.disconnect() }, 'Stop syncing on this device')));
}

/* ---------- scoring of single sounds: setup ---------- */
const assess = createAssess({ onStatus: () => { if (view === 'settings' && $('azure')) { $('azure').replaceWith(azureSection()); $('privacy').replaceChildren(...privacy()); } } });
function azureSection() {
  const s = assess.status(), keyNow = $('azureKey')?.value ?? '', regionNow = $('azureRegion')?.value ?? '';
  const key = h('input', { type: 'password', id: 'azureKey', autocomplete: 'off', placeholder: 'KEY 1', value: keyNow }), region = h('input', { type: 'text', id: 'azureRegion', autocomplete: 'off', spellcheck: false, placeholder: 'southeastasia', value: regionNow });
  return h('div.field', { id: 'azure' }, h('h2', 'Score every sound'),
    h('p.note', s.connected ? `Scoring is on (${s.region}). ${isPhone() ? 'In a lesson, select Check sounds and say it after the voice.' : 'After each recording in a lesson you see a score for every sound.'}` : 'Get a score for each single sound, not only for words, through your own Azure Speech resource from Microsoft.'),
    !s.connected && [h('ol.howto', h('li', h('a', { href: 'https://portal.azure.com/#create/Microsoft.CognitiveServicesSpeechServices', target: '_blank', rel: 'noreferrer' }, 'Create a Speech resource in Azure'), '. Choose a region near you, and the pricing tier Free F0. Other tiers cost money.'), h('li', 'Open the resource, then Keys and Endpoint. Copy KEY 1 and the Location/Region.'), h('li', 'Enter both here, on each device you practise with.')),
      h('form.row', { onsubmit: e => { e.preventDefault(); assess.connect(key.value, region.value); } }, h('label.visually-hidden', { htmlFor: 'azureKey' }, 'Azure key'), key, h('label.visually-hidden', { htmlFor: 'azureRegion' }, 'Azure region'), region, h('button', { id: 'azureConnect', disabled: s.busy }, 'Turn on')),
      h('p.note', 'The key is like a password. It’s kept in this browser, isn’t part of a backup or of syncing, and is sent only to Azure.')],
    h('p', { role: 'status', className: s.problem && !s.busy ? 'sync-problem' : 'note' }, s.busy ? 'Trying the key…' : s.problem?.text ?? ''),
    s.connected && h('button', { type: 'button', id: 'azureOff', onclick: () => assess.disconnect() }, 'Turn off and remove the key'));
}
const privacy = () => ['While you record, the browser sends the sound to its speech service (Microsoft for Edge, Google for Chrome, Apple for Safari) to turn it into text. ', assess.status().connected && 'For the score of each sound, this app also sends the recording, with the text you were reading, to your Azure resource. ', 'This app keeps the recording only until you move on, and never saves it. The mirror picture stays on this device: it isn’t recorded or sent.'].filter(Boolean);

/* ---------- voices ---------- */
const rate = () => state.settings.rate ?? 0.9;
const voice = () => { const v = englishVoices(); return v.find(x => x.voiceURI === state.settings.voice) ?? v[0]; };
const partner = () => { const mine = voice(); return englishVoices().find(v => v !== mine && v.lang === mine.lang) ?? mine; };
// A word the learner selects is said slowly and explained below the text it stands in.
const drawing = svg => { const t = document.createElement('template'); t.innerHTML = svg; return t.content; };      // drawings come from mouth.js and pictures.js only
function wordInfo(word) {
  const p = picture(word), m = meaning(word);
  return [p && h('span.picture', { 'aria-hidden': 'true' }, p.svg ? drawing(p.svg) : p.emoji), h('span.about', h('b', written(word)), ' ', phonetic(word), m && h('span', { lang: 'vi' }, m))];
}
function explain(target, word, slow = true) {
  model(word, slow, '#word');
  $('word')?.remove();
  if ([...document.querySelectorAll('.meaning[data-word]')].some(x => !x.hidden && x.getAttribute('data-word') === word)) return;      // already shown
  const say = h('div.wordface', faceOn() && h('div.mini', drawing(faceSvg()), h('span.face-now')), h('div.again', h('button.quiet', { type: 'button', title: 'Hear it again', onclick: () => model(word, false, '#word') }, '▶ Again'), h('button.quiet', { type: 'button', title: 'Hear it slowly', onclick: () => model(word, true, '#word') }, 'Slowly')));
  const card = h('div.card', { id: 'word', role: 'status' }, say, wordInfo(word), h('button.quiet', { type: 'button', 'aria-label': 'Close', onclick: () => card.remove() }, '×'));
  target.closest('#line, .hints, .words, p').after(card);
}
const tap = (word, ...shown) => h('span.tap', { title: 'Hear this word and see its meaning', onclick: e => explain(e.currentTarget, cleanWord(word)) }, shown);
// The model voice; the face beside the item moves with it, or the one in the word card for a single word there.
const model = (text, slow, scope = '.facebox') => { const r = slow ? rate() * 0.65 : rate(), f = state.settings.face === false ? null : animate(text, r, scope); return speak(text, { voice: voice(), rate: r, onStart: f?.start, onWord: f?.word, onEnd: f?.end }); };
const faceOn = () => state.settings.face !== false;
const faceBox = () => faceOn() && h('figure.facebox', { 'aria-hidden': 'true' }, drawing(faceSvg()), h('figcaption.face-now'));

/* ---------- frame ---------- */
function go(next) { leaveItem(); quiz = null; listening = null; view = next; render(); window.scrollTo(0, 0); }
function render() {
  const tab = (id, name) => h('button.tab', { type: 'button', onclick: () => go(id), 'aria-current': view === id ? 'page' : null }, name);
  $('top').replaceChildren(h('span.brand', APP_NAME), h('nav', { 'aria-label': 'Main' }, tab('today', 'Today'), tab('vocab', 'Vocabulary'), COURSE_INFO.listening && tab('listen', 'Listening'), tab('sounds', 'Sounds'), tab('lessons', 'Lessons'), tab('rewards', 'Rewards'), tab('settings', 'Settings')));
  $('top').hidden = view === 'practice' || Boolean(quiz && quiz.pos < quiz.items.length);
  const nav = $('top').querySelector('nav'), here = nav.querySelector('[aria-current]');            // a narrow menu scrolls sideways: show the open tab, never move the page
  if (here && nav.scrollWidth > nav.clientWidth) nav.scrollLeft += here.getBoundingClientRect().left - nav.getBoundingClientRect().left - 16;
  $('main').className = view;
  $('main').replaceChildren(...[!saved && h('p.alert', 'Your progress could not be saved in this browser. Download a backup in Settings before you close the page.'), ...{ today: todayView, practice: practiceView, summary: summaryView, vocab: vocabView, listen: listenView, sounds: soundsView, lessons: lessonsView, rewards: rewardsView, settings: settingsView }[view]()].filter(Boolean));
  mirror.settle();
  $('main').querySelector('h1')?.focus({ preventScroll: true });
}
const title = (...c) => h('h1', { tabIndex: -1 }, ...c);

/* ---------- today ---------- */
const openSession = () => state.current?.date === today() ? state.current : null;

function todayView() {
  const open = openSession(), doneToday = state.history.filter(x => x.date === today()), lesson = open ? lessonOf(open.lesson) : levelLesson(state, LESSONS, level()), r = rewardsNow(), n = r.streak.days;
  const due = dueWords(state, today()), detail = { warm: SOUNDS[lesson.sound].name, repeat: COURSE_INFO.lines, role: `With: ${lesson.role.who.toLowerCase()}`, grammar: lesson.grammar?.name, say: 'From Vietnamese, without the text', talk: lesson.talk?.question, review: due.length ? `${plural(due.length, 'word')} from earlier days` : 'The words you miss today' };
  const label = open ? 'Continue' : doneToday.length ? 'Practise another lesson' : 'Start today’s practice';
  return [sync.status().problem?.kind === 'auth' && sync.status().connected && h('p.alert', 'Syncing has stopped: GitHub no longer accepts your code. Enter a new one in Settings.'),
    askGoogle() && h('div.alert.google', { id: 'gBanner' }, h('span', drive.status().problem.kind === 'allow' ? drive.status().problem.text : 'Your progress is saved on this device. Sign in again to sync it with Google Drive.'), h('button', { type: 'button', id: 'gBannerSignIn', onclick: () => drive.signIn() }, 'Sign in with Google')), h('div.board',
    h('section.sign', { 'aria-label': 'Today’s practice' },
      h('div.plate', `Level ${lesson.level} · Lesson ${lesson.id}`),
      title(lesson.title),
      h('ol.route', stepsOf(lesson, !open || !!open.grammar).map(s => h('li', h('span.place', s.name), h('span.via', detail[s.id]), h('span.dist', s.min, h('small', ' min'))))),
      h('button.go', { type: 'button', id: 'start', onclick: () => open ? go('practice') : begin(lesson.id) }, label)),
    h('aside',
      h('section', h('h2', 'Streak'),
        h('p.streak', h('b', n), n === 1 ? ' day' : ' days'),
        h('p.note', { id: 'streakNote' }, doneToday.length ? 'Done for today.' : n ? 'Practise today to keep it.' : 'Finish one session to start it.', r.streak.freezes ? ` ${plural(r.streak.freezes, 'freeze')} ready: a missed day won’t break it.` : ''), calendar(r.streak.frozen)),
      h('section', h('h2', 'This week'), h('div.row.goal', ring(r.week), h('p.note', r.week.reached ? 'Weekly goal reached. Well done!' : `${plural(r.week.goal - r.week.done, 'more day')} to reach your goal.`))),
      h('section', h('h2', 'Rank'), rankLine(r.xp), h('button', { type: 'button', id: 'toRewards', onclick: () => go('rewards') }, `Badges: ${r.badges.filter(b => b.got).length} of ${r.badges.length}`)),
      h('section', h('h2', 'Words to practise'), weakList()),
      vocabStats(state, today()).due > 0 && h('section', h('h2', 'Vocabulary'), h('p', { id: 'vocabDue' }, `${plural(vocabStats(state, today()).due, 'word')} to review.`), h('button', { type: 'button', onclick: () => go('vocab') }, 'Review vocabulary'))))].filter(Boolean);
}

function calendar(frozen = new Set()) {
  const t = today(), [y, m, d] = t.split('-').map(Number), weekday = (new Date(y, m - 1, d).getDay() + 6) % 7, first = addDays(t, -weekday - 28), done = new Set(state.history.map(x => x.date));
  return h('ol.cal', { 'aria-label': 'Last five weeks' }, ['M', 'T', 'W', 'T', 'F', 'S', 'S'].map(x => h('li.dow', { 'aria-hidden': 'true' }, x)),
    Array.from({ length: 35 }, (_, i) => addDays(first, i)).map(k => h(`li${done.has(k) ? '.done' : frozen.has(k) ? '.frozen' : ''}${k === t ? '.now' : ''}${k > t ? '.later' : ''}`, { title: `${k}${done.has(k) ? ': practised' : frozen.has(k) ? ': kept by a freeze' : ''}`, 'aria-label': `${k}${done.has(k) ? ', practised' : frozen.has(k) ? ', kept by a freeze' : ''}` }, Number(k.slice(8)))));
}

function weakList() {
  const words = Object.entries(state.weak).sort((a, b) => a[1].due < b[1].due ? -1 : a[1].due > b[1].due ? 1 : b[1].misses - a[1].misses);
  if (!words.length) return h('p.note', state.mastered.length ? `None left. You have mastered ${plural(state.mastered.length, 'word')}.` : 'Words you miss appear here and come back on later days until you say them well.');
  return [h('ul.words', words.slice(0, 16).map(([w, x]) => h('li', h('button', { type: 'button', title: `Missed ${plural(x.misses, 'time')}. Select to hear it and see its meaning.`, onclick: e => explain(e.currentTarget, w, false) }, written(w))))),
    h('p.note', [words.length > 16 && `And ${words.length - 16} more. `, state.mastered.length > 0 && `${plural(state.mastered.length, 'word')} mastered.`])];
}

/* ---------- practice ---------- */
let items = [], take = null, last = null, clock = 0, token = 0, finished = null, revealed = false;
const session = () => state.current;

function begin(id) {
  if (openSession() && !confirm('You have an unfinished session. Start a new one instead?')) return;
  state.current = { date: today(), lesson: id, pos: 0, results: {}, wpm: null, secs: 0, review: null, grammar: true };
  keep(); go('practice');
}
const buildItems = () => { const s = session(), lesson = lessonOf(s.lesson); items = sessionItems(lesson, SOUNDS[lesson.sound], warmSet(lesson), s.review ?? [], !!s.grammar); };

function leaveItem() {
  token++; hush();
  if (take) { take.stop(); take = null; }
  if (last?.url) URL.revokeObjectURL(last.url);
  last = null;
  if (clock && session()) session().secs += Math.round(Math.min(120, (performance.now() - clock) / 1000));
  clock = 0;
}

function next() {
  leaveItem();
  const s = session(); s.pos++;
  if (s.pos >= items.length && !s.review) { s.review = reviewWords(state, s.date); buildItems(); }
  if (s.pos >= items.length) {
    const before = rewardsNow(), { date, lesson, wpm, secs } = s;
    finished = { date, lesson, wpm, secs, ...finishSession(state), before };
    if (finished.counted) { finished.reward = rewardOf(before, rewardsNow()); if (finished.reward.cheer) queueMicrotask(confetti); }
    keep(); go('summary'); syncAll(); return;
  }
  keep(); go('practice');
}
function back() { leaveItem(); session().pos--; keep(); go('practice'); }

const INTRO = { warm: 'Say the word', repeat: 'Listen, then say it', grammar: 'Say it with the pattern', role: 'Answer with this line', say: 'Say it in English', talk: 'Speak for about a minute', review: 'Say it clearly' };

// The Vietnamese meaning stays hidden until the learner asks, and hides again on the next item (in a course for beginners: the other way round).
const vi = text => { const m = meaning(text); return m && h('span.meaning', { lang: 'vi', hidden: !revealed }, m); };
const viWord = word => h('div.meaning.card', { hidden: !revealed, 'data-word': word }, wordInfo(word));
function reveal() {
  revealed = !revealed;
  if (revealed && $('word') && document.querySelector('.meaning[data-word]')) $('word').remove();
  for (const el of document.querySelectorAll('.meaning')) el.hidden = !revealed;
  $('revealText').textContent = revealText();
}
const revealText = () => revealed ? 'Hide meaning' : 'Reveal meaning';

function practiceView() {
  revealed = COURSE_INFO.showVi;
  buildItems();
  const s = session(), item = items[s.pos], lesson = lessonOf(s.lesson), sound = SOUNDS[lesson.sound], step = STEPS.find(x => x.id === item.step), inStep = items.filter(x => x.step === item.step), at = inStep.indexOf(item);
  clock = performance.now();
  const mine = token;
  queueMicrotask(async () => {           // each item opens with the voice
    if (mine !== token || item.kind === 'talk' || item.hide) return;
    if (item.them) await speak(item.them, { voice: partner(), rate: rate() }); else await model(item.text);
  });
  const note = item.step === 'warm' && h('aside.tip', h('b', sound.name), h('p', sound.tip), state.settings.vi !== false && h('p', { lang: 'vi' }, sound.vi), item.kind === 'pair' && mouths(sound, item));
  return [
    h('div.bar',
      h('ol.steps', { 'aria-label': 'Steps' }, stepsOf(lesson, !!s.grammar).map(x => {
        const all = items.map((it, i) => [it, i]).filter(([it]) => it.step === x.id), done = all.length ? all.filter(([, i]) => i < s.pos).length / all.length : 0;
        return h('li', { 'aria-current': x === step ? 'step' : null }, x.name, h('i', { style: `--done:${done}` }));
      })),
      h('button.quiet', { type: 'button', onclick: () => go('today') }, 'Save and exit')),
    h('section.stage',
      h('p.cue', title(INTRO[item.step]), inStep.length > 1 && h('span', `${at + 1} of ${inStep.length}`)),
      item.kind !== 'talk' && faceBox(),
      item.step === 'role' && at === 0 && h('p.setup', lesson.role.setup, vi(lesson.role.setup)),
      item.step === 'grammar' && pattern(lesson.grammar),
      item.them && h('div.them', h('span', lesson.role.who), h('p', annotated(item.them)), vi(item.them), h('button.quiet', { type: 'button', onclick: () => speak(item.them, { voice: partner(), rate: rate() }) }, 'Hear again')),
      item.kind === 'talk' ? h('div', h('p.question', annotated(lesson.talk.question)), vi(lesson.talk.question), h('ul.hints', lesson.talk.hints.map(x => h('li', annotated(x), vi(x))))) : item.cue ? [h('p.prompt.use', h('span', 'Use '), h('b', item.cue)), vi(item.text), h('div', { id: 'line' }, s.results[s.pos] === undefined ? [] : sentence(item))] : item.hide ? [h('p.prompt', { lang: 'vi' }, meaning(item.text)), h('div', { id: 'line' }, s.results[s.pos] === undefined ? [] : sentence(item))] : [h('div', { id: 'line' }, sentence(item)), item.kind === 'pair' ? h('div.meanings', viWord(item.text), viWord(item.not)) : item.kind === 'word' ? viWord(item.text) : vi(item.text)],
      h('div', { id: 'feedback' }, item.step === 'repeat' && at === 0 && s.results[s.pos] === undefined && h('p.note', 'Heavy words carry the stress; light words are quick and soft. Select any word to hear it and see its meaning.')),
      controls(item),
      note),
  ].filter(Boolean);
}

// The pattern of a grammar step: its name, what it means in Vietnamese, the frame with a gap and one sentence made with it.
const framed = (frame, cue) => { const [before, after] = frame.split('___'), end = after.match(/^[^\s]*/)[0]; return cue ? [before, h('b', cue), after] : [before, h('span.hold', h('span.gap', '…'), end), after.slice(end.length)]; };      // the mark after the gap stays on its line
const pattern = g => h('aside.pattern', h('b', g.name), h('p', { lang: 'vi' }, g.vi), h('p.frame', framed(g.frame)),
  h('p.example', h('span', 'Example: '), framed(g.frame, g.model.cue), ' ', h('button.quiet', { type: 'button', onclick: () => model(g.model.text) }, 'Hear it')), vi(g.model.text));

const phonetic = text => state.settings.phon === false ? [] : transcribe(text).map(p => p && h('span.phon', `/${p}/`));

// Running text with the phonetic spelling under each word.
function annotated(text) {
  const phon = state.settings.phon === false ? [] : transcribe(text);
  return text.split(/\s+/).flatMap((w, i) => [i ? ' ' : '', tap(w, phon[i] ? h('ruby', w, h('rt', { 'aria-hidden': 'true' }, `/${phon[i]}/`)) : w)]);
}

function sentence(item, result) {
  if (item.kind === 'pair') return h('p.pair', h('span.target', tap(item.text, item.text), phonetic(item.text)), h('span.versus', 'not ', h('button', { type: 'button', onclick: e => explain(e.currentTarget, item.not, false), title: 'Hear this word and see its meaning' }, item.not), ' ', phonetic(item.not)));
  const phon = phonetic(item.text);
  const words = result ?? item.text.split(/\s+/).map(text => ({ text }));
  const shown = w => item.mark ? item.mark.split('·').flatMap((x, i) => [i ? '·' : '', x === x.toUpperCase() ? h('b', x.toLowerCase()) : x]) : item.kind === 'word' ? written(w.text) : w.text;
  return h(`p.line${item.kind === 'word' ? '.single' : ''}`, words.map((w, i) => h('span.slot', h(`button.word${isFunctionWord(w.text) ? '.light' : ''}${w.status ? '.' + w.status : ''}`, { type: 'button', onclick: e => explain(e.currentTarget, cleanWord(w.text)), title: 'Hear this word and see its meaning' }, shown(w)), phon[i],
    w.status === 'wrong' && h('small', w.heard ? `heard “${w.heard}”` : 'not clear'), w.status === 'missed' && h('small', 'not heard'))));
}

function controls(item) {
  const s = session(), tried = s.results[s.pos] !== undefined, talk = item.kind === 'talk';
  return h('div.controls',
    h('div.main',
      btn('record', 'R', h('span', { id: 'recordText' }, tried ? 'Try again' : 'Record'), { className: 'record', onclick: () => record(item) })),
    h('div.more',
      h('div.group', { role: 'group', 'aria-label': 'Hear' },
      !talk && btn('listen', 'L', 'Listen', { onclick: () => model(item.text) }),
      !talk && btn('slow', 'S', 'Slowly', { onclick: () => model(item.text, true) }),
      !talk && !isPhone() && btn('playMe', 'P', 'Play me', { disabled: true, title: 'Hear only your last recording', onclick: () => last?.url && playTake(last.url) }),
      !(talk && isPhone()) && btn('compare', 'C', talk ? 'Play my answer' : isPhone() && assess.status().connected ? 'Check sounds' : 'Compare', { disabled: !isPhone(), onclick: () => compare(item) })),
      item.hide && btn('answer', 'A', 'Show English', { onclick: () => $('line').replaceChildren(sentence(item)) }),
      btn('reveal', 'V', h('span', { id: 'revealText' }, revealText()), { onclick: reveal }),
      h('div.nav', s.pos > 0 && btn('back', 'B', 'Back', { onclick: back }),
        btn('next', 'N', tried ? 'Next' : 'Skip', { onclick: next, className: tried ? 'ready' : '' }))));
}

async function compare(item) {
  if (isPhone()) return compareOnPhone(item);
  if (!last?.url) return;
  const url = last.url;
  if (item.kind === 'talk' || await model(item.text)) await playTake(url);
}

// A phone can't record while it recognises, so here the learner says it once more after the voice.
const OTHERS = ['listen', 'slow', 'compare', 'back', 'next', 'hint', 'answer'], enable = on => { for (const id of OTHERS) if ($(id)) $(id).disabled = !on; };
async function compareOnPhone(item) {
  const mine = token, button = $('record'), label = $('recordText'), was = label.textContent;
  enable(false); button.disabled = true;
  await model(item.text);
  if (mine !== token) return;
  feedback('mid', 'Now you: say it.');
  button.disabled = false; button.classList.add('on'); label.textContent = 'Stop';
  take = startRecording({ max: 2500 + item.text.split(/\s+/).length * 600, onLevel: x => button.style.setProperty('--level', x.toFixed(2)) });
  const url = await take.done;
  if (mine !== token) { if (url) URL.revokeObjectURL(url); return; }
  take = null; enable(true); button.disabled = false; button.classList.remove('on'); label.textContent = was;
  if (!url) return trouble(item, { problem: 'mic' });
  if (last?.url) URL.revokeObjectURL(last.url);
  last = { url };
  feedback('mid', 'This is you.', h('p', h('button', { type: 'button', id: 'mine', onclick: () => playTake(url) }, 'Play me again'), ' ', h('button', { type: 'button', onclick: () => model(item.text) }, 'Play the voice')));
  scoreSounds(item, url);
  playTake(url);                       // some phones only play after a tap: then the button does it
}

async function record(item) {
  if (take) { take.stop(); $('record').disabled = true; return; }
  hush();
  if (last?.url) URL.revokeObjectURL(last.url);
  last = null;
  if ($('playMe')) $('playMe').disabled = true;
  const mine = token, talk = item.kind === 'talk', recall = item.kind === 'recall', button = $('record'), feedback = $('feedback'), heard = h('p.heard', 'Listening…'), started = performance.now();
  button.classList.add('on'); $('recordText').textContent = 'Stop';
  enable(false);
  if (!talk && !recall && !item.hide) $('line').replaceChildren(sentence(item));       // a hidden sentence shows with its result
  feedback.replaceChildren(...talk ? [h('p.timer', { id: 'timer' }, '0:00'), heard] : [heard]);
  const ticking = talk && setInterval(() => { const t = Math.floor((performance.now() - started) / 1000); $('timer').textContent = `${Math.floor(t / 60)}:${String(t % 60).padStart(2, '0')}`; }, 250);
  say('Recording');
  take = startTake({ lang: langTag(voice()), quiet: talk ? 0 : item.kind === 'line' ? 2200 : 1300, max: talk ? 180000 : 20000, onText: t => { if (mine === token) heard.textContent = t; }, onFail: () => { if (mine === token) heard.textContent = 'Recording… Select Stop when you have finished.'; }, onStop: () => { if (mine === token) { button.disabled = true; $('recordText').textContent = 'Checking…'; } }, onLevel: x => button.style.setProperty('--level', x.toFixed(2)) });
  const result = await take.done;
  clearInterval(ticking);
  if (mine !== token) { if (result.url) URL.revokeObjectURL(result.url); return; }       // the learner has moved on
  take = null; last = result;
  button.classList.remove('on'); button.disabled = false; $('recordText').textContent = 'Try again';
  enable(true);
  if ($('compare')) $('compare').disabled = !isPhone() && !result.url;
  if ($('playMe')) $('playMe').disabled = !result.url;
  if (!talk && !recall && result.url && result.problem === 'service' && !result.text && assess.status().connected) return judgeBySounds(item, result);
  (talk ? judgeTalk : recall ? judgeAnswer : judge)(item, result);
  if (!talk && !recall && result.url && result.text) scoreSounds(item, result.url);
}

function attempted(value) { const s = session(); s.results[s.pos] = value; keep(); const n = $('next'); n.classList.add('ready'); n.querySelector('.label').textContent = 'Next'; }
function feedback(tone, text, ...more) { $('feedback').replaceChildren(h(`p.verdict.${tone}`, text), ...more.filter(Boolean)); say(text); }

function trouble(item, result) {
  if (result.problem === 'mic') return feedback('bad', 'The browser can’t use your microphone.', h('p.note', isPhone() ? 'Allow the microphone for this page in your browser’s site settings. Until then, say it aloud after the voice and rate yourself.' : 'Plug one in, or select the microphone icon in the address bar and allow it. Until then, say it aloud after the voice and rate yourself.'), rate_(item));
  if (result.problem === 'service' && !result.text) {
    const why = isBrave() ? 'Brave has no speech recognition service.' : canRecognise() ? 'The browser’s speech recognition didn’t answer.' : 'This browser has no speech recognition.';
    const compareNow = 'select Compare to hear the voice and then yourself, and rate it.';
    return feedback('bad', why, h('p.note', canRecognise() && !isBrave() ? `Check your internet and try again. If it keeps failing, restart the browser. Until then, ${compareNow}` : `For word-by-word feedback, use Edge on a PC, Chrome on Android or Safari on iPhone. Here, ${compareNow}`), rate_(item));
  }
  return feedback('mid', 'No words came through.', h('p.note', 'Speak a little louder or closer to the microphone, then try again. This try doesn’t count.'));
}
function rate_(item) {
  const done = good => () => { if (item.kind !== 'line' && item.kind !== 'talk') { recordWord(state, item.text, good, session().date, undefined, true); } attempted(null); feedback(good ? 'good' : 'mid', good ? 'Good. Go on to the next one.' : 'Listen once more, then try again.', document.querySelector('.sounds')); };
  return h('div.rate', h('span', 'How was it?'), h('button', { type: 'button', onclick: done(true) }, 'Good'), h('button', { type: 'button', onclick: done(false) }, 'Needs work'));
}

// Adds the score of every sound below the feedback. Whatever replaces the feedback (a new try, the next item) also drops a score that comes late.
async function scoreSounds(item, url) {
  if (!assess.status().connected) return;
  const box = h('div.sounds', h('p.note', 'Checking each sound…'));
  $('feedback').append(box);
  const r = await assess.check(item.text, toWav(url));
  if (box.isConnected) showSounds(item, url, r, box);
}
function showSounds(item, url, r, box) {
  if (r.problem) { box.replaceChildren(h('p.note', r.problem.text), h('button', { type: 'button', id: 'rescore', onclick: () => { box.remove(); scoreSounds(item, url); } }, 'Check the sounds again')); say(r.problem.text); return; }
  const weakest = worst(r), detail = h('div'), chips = [], verdict = weakest ? 'Select a sound to see how to make it.' : r.words.some(w => w.missed) ? 'The sounds you said were good.' : 'Every sound was good.';
  let first = () => {};
  const show = (w, s, chip) => {
    for (const c of chips) c.setAttribute('aria-pressed', String(c === chip));
    const p = phone(s.ipa), heading = `In “${written(w.text)}”: ${s.score === null ? 'no score' : `${s.score} of 100`}${s.heard ? `, closer to /${s.heard}/` : ''}`, hear = p.word && h('button', { type: 'button', onclick: () => model(p.word) }, `Hear “${p.word}”`, ' ', phonetic(p.word));
    detail.replaceChildren(h('figure.mouth', { id: 'phone' }, p.shape && h('div.views', drawing(sideView(p.shape)), drawing(frontView(p.shape))),
      h('figcaption', h('span.for', heading), h('b.ipa', `/${s.ipa}/`), h('p', p.en ?? 'Listen to the word slowly and copy it.'), p.vi && state.settings.vi !== false && h('p', { lang: 'vi' }, p.vi), hear)));
  };
  box.replaceChildren(h('h2', 'Your sounds', r.score !== null && h('span', ` ${r.score} of 100`)), h('p.note', verdict),
    h('div.spoken-line', r.words.map((w, i) => h('div.spoken', h('b', written(w.text)), w.missed ? h('span.note', 'not heard') : h('div', w.sounds.map((s, j) => {
      const chip = h(`button.phone.${s.level}`, { type: 'button', 'aria-label': `${s.ipa} in ${w.text}: ${s.score === null ? 'no score' : `${s.score} of 100`}`, 'aria-pressed': 'false', onclick: () => show(w, s, chip) }, h('span', s.ipa), ' ', h('small', s.score ?? '–'));
      chips.push(chip);
      if (weakest?.[0] === i && weakest[1] === j) first = () => show(w, s, chip);
      return chip;
    }))))), detail);
  first();
  say(`Sounds checked. ${verdict}`);
}

function judge(item, result) {
  if (!result.text) return trouble(item, result);
  const day = session().date;
  if (item.kind === 'pair') {
    const { status, heard } = pairResult(item.text, item.not, result.guesses);
    if (status === 'ok' || status === 'partner') recordWord(state, item.text, status === 'ok', day, undefined, true);
    attempted({ ok: 100, close: 50, partner: 0 }[status] ?? null);
    if (status === 'ok') return feedback('good', `Clear: “${item.text}”.`);
    if (status === 'partner') return feedback('bad', `That sounded like “${heard}”.`, h('p.note', 'Select Compare and listen for the difference.'));
    return feedback('mid', status === 'close' ? `Close. The app first heard “${heard}”.` : `The app heard “${heard}”.`, h('p.note', 'Single short words are hard for it, so trust your ear: select Compare.'));
  }
  judgeWords(item, score(item.text, result.text), result.text);
}
function judgeWords(item, r, heard) {
  $('line').replaceChildren(sentence(item, r.words));
  for (const w of r.words) recordWord(state, w.text, w.status === 'ok', session().date, undefined, item.kind === 'word');
  attempted(r.pct);
  const missed = r.words.filter(w => w.status !== 'ok').length;
  if (!missed) return feedback('good', item.mark ? 'Understood. Now compare the stress.' : item.kind === 'word' ? 'Clear.' : 'Every word was clear.');
  if (item.kind === 'word') return feedback('bad', heard ? `The app heard “${heard}”.` : 'Not clear yet.', h('p.note', 'Select Slowly, then try again.'));
  feedback(r.pct >= 70 ? 'mid' : 'bad', `${r.words.length - missed} of ${plural(r.words.length, 'word')} clear.`, h('p.note', 'Select a marked word to hear it slowly, then try the whole sentence again.'));
}

// Without the browser's recogniser, Azure's scores also decide which words were clear.
async function judgeBySounds(item, result) {
  const wait = h('p.heard', 'Checking each sound…'); $('feedback').replaceChildren(wait);
  const r = await assess.check(item.text, toWav(result.url)), box = h('div.sounds');
  if (!wait.isConnected) return;
  if (r.problem?.kind === 'silence') return trouble(item, { problem: null });
  if (r.problem) trouble(item, result);
  else if (item.kind === 'pair') {
    const good = wordsFrom(item.text, r).pct === 100;
    recordWord(state, item.text, good, session().date, undefined, true); attempted(good ? 100 : 0);
    feedback(good ? 'good' : 'bad', good ? `Clear: “${item.text}”.` : `Not clear yet: “${item.text}”.`);
  } else judgeWords(item, wordsFrom(item.text, r));
  if (!r.problem) $('feedback').append(h('p.note', 'Azure checked the words, because this browser’s speech recognition isn’t available.'));
  $('feedback').append(box); showSounds(item, result.url, r, box);
}

function judgeTalk(item, result) {
  const lesson = lessonOf(session().lesson), sample = h('details.sample', h('summary', 'Sample answer'), h('p', annotated(lesson.talk.sample)), vi(lesson.talk.sample), h('button.quiet', { type: 'button', onclick: () => model(lesson.talk.sample) }, 'Listen to it'));
  if (!result.text) { trouble(item, result); $('feedback').append(sample); return; }
  const f = fluency(result.text, result.seconds), enough = f.words >= 20 && result.seconds >= 5;       // too short a time gives a meaningless pace
  if (f.words >= 10) { session().wpm = enough ? f.wpm : null; attempted(null); }
  const pace = !enough ? 'Say a little more to measure your pace.' : f.wpm < 90 ? 'Slow and careful. Aim for 110 to 150.' : f.wpm < 110 ? 'Nearly there. Aim for 110 to 150.' : f.wpm <= 160 ? 'A comfortable pace.' : 'Fast. Slow down so that word endings stay clear.';
  feedback(enough ? 'good' : 'mid', enough ? 'This is what came through.' : 'That was short. Try for five or six sentences.',
    h('blockquote', result.text),
    h('dl.facts', h('div', h('dt', 'Words'), h('dd', f.words)), enough && h('div', h('dt', 'Words per minute'), h('dd', f.wpm)), h('div', h('dt', 'Fillers heard'), h('dd', f.fillers))),
    h('p.note', pace), sample);
}

/* ---------- listening ---------- */
let listening = null;          // { call, answers, result }: the call on screen. Only the best score is kept.
const SPEED = { 1: 0.85, 2: 1, 3: 1.15 }, speaker = who => who === 'p' ? partner() : voice();
const keyed = btn;
function openCall(id) { leaveItem(); listening = { call: CALLS.find(c => c.id === id), answers: {}, result: null }; render(); window.scrollTo(0, 0); }
async function playCall(slow) {
  leaveItem();
  const mine = token, { call } = listening, r = rate() * SPEED[call.level] * (slow ? 0.7 : 1);
  for (const [who, text] of call.lines) { if (mine !== token) return; await speak(text, { voice: speaker(who), rate: r }); }
}
function checkCall() {
  const l = listening; leaveItem();
  l.result = check(l.call, l.answers); recordListen(state, l.call.id, l.result.pct); keep(); syncAll(); render();
  say(`${l.result.fields.filter(f => f.ok).length} of ${l.result.fields.length} right.`);
}

function listenView() {
  if (!listening) return listenHome();
  const { call, answers, result } = listening, same = CALLS.filter(c => c.kind === call.kind), after = same[same.indexOf(call) + 1], talk = call.kind === 'consult';
  const field = (f, n) => {
    const [, en, vi] = FIELDS.find(([k]) => k === f.key), r = result?.fields.find(x => x.key === f.key);
    const pick = (o, b) => { answers[f.key] = o; for (const x of b.parentNode.children) x.setAttribute('aria-pressed', String(x === b)); };
    return h(`fieldset.booking-field${r ? (r.ok ? '.right' : '.wrong') : ''}`, h('legend', en, ' ', h('span', { lang: 'vi' }, `· ${vi}`)),
      h('div.choices', shown(f.options, call.id, n).map(o => h(`button.choice${r && o === f.answer ? '.answer' : ''}`, { type: 'button', 'aria-pressed': String(answers[f.key] === o), disabled: Boolean(result), onclick: e => pick(o, e.currentTarget) }, o))),
      r && !r.ok && h('p.note', 'Answer: ', h('b', f.answer)));
  };
  return [h('div.bar', h('span.count', `${talk ? 'Consultation' : 'Call'} ${same.indexOf(call) + 1} of ${same.length} · Level ${call.level}`), h('button.quiet', { type: 'button', onclick: () => go('listen') }, 'All calls')),
    h('section.stage', title(call.title),
      h('p.note', talk ? 'A patient asks about an implant. Listen, then fill in the consultation note. You can listen as often as you like.' : 'A patient calls the clinic. Listen, then fill in the booking form. You can listen as often as you like.'),
      h('div.controls', h('div.main', keyed('play', 'P', talk ? 'Listen' : 'Listen to the call', { className: 'record', onclick: () => playCall(false) })), h('div.more', keyed('slow', 'S', 'Slowly', { onclick: () => playCall(true) }))),
      h('div.booking', call.form.map(field)),
      result ? [h(`p.verdict.${result.pct === 100 ? 'good' : result.pct >= 50 ? 'mid' : 'bad'}`, { id: 'listenResult' }, `${result.fields.filter(f => f.ok).length} of ${result.fields.length} right.`),
        h('details.transcript', { open: true }, h('summary', 'What they said'), h('ol', call.lines.map(([who, en, vi]) => h('li', h('span.who', who === 'p' ? 'Patient' : talk ? 'Consultant' : 'Clinic'), h('p', annotated(en)), h('p.note', { lang: 'vi' }, vi), h('button.quiet', { type: 'button', onclick: () => speak(en, { voice: speaker(who), rate: rate() }) }, 'Hear again'))))),
        h('div.row', h('button', { type: 'button', id: 'again', onclick: () => openCall(call.id) }, 'Try again'), after && h('button.go', { type: 'button', id: 'nextCall', onclick: () => openCall(after.id) }, talk ? 'Next consultation' : 'Next call'))]
        : h('div.row', keyed('check', 'K', 'Check', { className: 'go', onclick: checkCall })))];
}

function listenHome() {
  const best = id => state.listen?.[id]?.best;
  const list = calls => h('ol.calls', calls.map(c => h('li', h('button', { type: 'button', onclick: () => openCall(c.id) }, h('span.num', c.id), ' ', c.title, ` · level ${c.level}`, best(c.id) !== undefined && h('small', ` · best ${best(c.id)}%`)))));
  return [title('Listening'),
    h('section', h('h2', 'Phone bookings'), h('p.note', 'A patient calls the clinic. Fill in the booking form: name, day, time and problem; at level 3 also the phone number.'), list(CALLS.filter(c => c.kind === 'booking'))),
    h('section', h('h2', 'Implant consultations'), h('p.note', 'A patient asks about an implant. Fill in the consultation note: the tooth, the worry, the choice, the price, the time and the next step.'), list(CALLS.filter(c => c.kind === 'consult')))];
}

/* ---------- vocabulary ---------- */
let quiz = null;             // { items, pos, known, missed }: one round. Answers are kept at once, so a round can be left at any time.
function startQuiz() { leaveItem(); quiz = { items: round(state, today()), pos: 0, known: 0, missed: [] }; render(); window.scrollTo(0, 0); }

function vocabView() {
  if (!quiz) return vocabHome();
  const item = quiz.items[quiz.pos];
  if (!item) return vocabEnd();
  const p = picture(item.word);
  return [h('div.bar', h('span.count', `${quiz.pos + 1} of ${quiz.items.length}`), h('button.quiet', { type: 'button', onclick: () => { go('vocab'); syncAll(); } }, 'Stop')),
    h('section.stage',
      h('p.cue', title('Say the English word')),
      h('div.ask', p && h('span.picture', { 'aria-hidden': 'true' }, p.svg ? drawing(p.svg) : p.emoji), h('p', { lang: 'vi' }, meaning(item.word))),
      h('p.gap', { id: 'gap' }, gap(item.text, item.word).map(x => x ?? h('span.blank', { 'aria-label': 'missing word' }, '\u00a0'))),
      h('div', { id: 'feedback' }),
      h('div.controls', { id: 'answering' },
        h('div.main', btn('record', 'R', h('span', { id: 'recordText' }, 'Record'), { className: 'record', onclick: () => record({ kind: 'recall', ...item }) })),
        h('div.more', btn('hint', 'H', 'First letter', { onclick: e => { for (const b of document.querySelectorAll('.blank')) b.textContent = item.word[0] + ' …'; e.currentTarget.disabled = true; } }),
          btn('answer', 'A', 'Show answer', { onclick: () => showAnswer(item, false) }))))];
}

// Once the answer is on screen: either it was said, or the learner decides.
function showAnswer(item, said) {
  hush();
  const pick = (id, key, text, known) => btn(id, key, text, { className: known && said ? 'ready' : '', onclick: () => nextWord(item, known) });
  $('gap').replaceChildren(...item.text.split(/([\p{L}\p{N}'’-]+)/u).map(x => cleanWord(x) === item.word ? h('b', x) : x));
  $('feedback').replaceChildren(...[said && h('p.verdict.good', 'Right.'), h('div.card', wordInfo(item.word)), h('p.note', { lang: 'vi' }, meaning(item.text))].filter(Boolean));
  $('answering').replaceChildren(h('div.more', said ? pick('next', 'N', 'Next', true) : [pick('knew', 'K', 'I knew it', true), pick('forgot', 'F', 'I forgot', false)], btn('listen', 'L', 'Listen', { onclick: () => model(item.word) })));
  say(`${said ? 'Right. ' : ''}${item.word}`);
  model(item.word);
}

function judgeAnswer(item, result) {
  if (!result.text) {
    const why = result.problem === 'mic' ? 'The browser can’t use your microphone.' : result.problem === 'service' ? 'Speech recognition isn’t available now.' : 'No words came through.';
    return feedback('mid', why, h('p.note', result.problem ? 'Say the word aloud, then select Show answer and decide yourself.' : 'Try again a little louder, or select Show answer.'));
  }
  const { status, heard } = judgeRecall(item.word, result.guesses);
  if (status === 'ok') return showAnswer(item, true);
  if (status === 'same') return feedback('mid', `“${heard}” has this meaning too.`, h('p.note', 'The sentence here uses another word. Select First letter for a hint.'));
  feedback('mid', `The app heard “${heard}”.`, h('p.note', 'Try again, or select Show answer. If it misheard you, you can still choose “I knew it”.'));
}

function nextWord(item, known) {
  leaveItem();
  if (!item.again) {                   // the repeat at the end of a round is only for practice
    recordRecall(state, item.word, known, today()); keep();
    if (known) quiz.known++; else { quiz.missed.push(item.word); quiz.items.push({ ...item, again: true }); }
  }
  quiz.pos++; render(); window.scrollTo(0, 0);
  if (quiz.pos >= quiz.items.length) syncAll();
}

const facts = v => h('dl.facts', h('div', h('dt', 'To review today'), h('dd', v.due)), h('div', h('dt', 'Learning'), h('dd', v.learning)), h('div', h('dt', 'Known well'), h('dd', v.learned)));
function vocabHome() {
  const v = vocabStats(state, today()), n = round(state, today()).length;
  return [h('section.finish', title('Vocabulary'), h('p', 'See the Vietnamese meaning, and say the English word. Words come from the lessons you have done. Words you know come back later and later; words you forget come back tomorrow.'), facts(v),
    n ? h('button.go', { type: 'button', id: 'quiz', onclick: startQuiz }, v.due ? `Review ${plural(n, 'word')}` : `Learn ${plural(n, 'new word')}`) : h('p.note', 'Nothing to review today. Finish another lesson to get new words.'))];
}
function vocabEnd() {
  const { known, missed } = quiz, total = known + missed.length, v = vocabStats(state, today()), n = round(state, today()).length;
  return [h('section.finish', title(`${known} of ${plural(total, 'word')} known`),
    missed.length > 0 && h('div', h('h2', 'Coming back tomorrow'), h('ul.words', missed.map(w => h('li', h('button', { type: 'button', onclick: e => explain(e.currentTarget, w, false) }, written(w)))))), facts(v),
    h('div.row', h('button.go', { type: 'button', onclick: () => go('today') }, 'Back to Today'), n > 0 && h('button', { type: 'button', id: 'quiz', onclick: startQuiz }, v.due ? `Review ${n} more` : `Learn ${plural(n, 'more word')}`)))];
}

/* ---------- mouth shapes ---------- */
function mouth(key, heading, hear) {
  const s = SHAPES[key];
  return h('figure.mouth', h('div.views', drawing(sideView(key)), drawing(frontView(key))),
    h('figcaption', heading && h('span.for', heading), h('b.ipa', `/${s.ipa}/`), h('span.voicing', s.voice ? 'Voice on' : 'No voice'), h('p', s.en), state.settings.vi !== false && h('p', { lang: 'vi' }, s.vi),
      hear && h('button', { type: 'button', onclick: () => model(s.word) }, `Hear “${s.word}”`, ' ', phonetic(s.word))));
}
const legend = () => h('p.legend', h('span', h('i.x', '×'), ' the air stops here'), h('span', h('i', '←'), ' the air flows out'), h('span', h('i', '≈'), ' your throat buzzes'));
function mouths(sound, item) {
  const shapes = shapesFor(sound, item.text);
  if (!shapes) return null;
  const order = (list, i) => list.length > 1 ? `${i + 1}. ` : '';
  return [mirror.control, h('div.mouths',
    shapes.say.length ? shapes.say.map((k, i) => mouth(k, `${order(shapes.say, i)}In “${item.text}”`)) : h('p.vowel', `“${item.text}” ends on the vowel. Don’t add /${shapes.not.map(k => SHAPES[k].ipa).join('')}/.`),
    mirror.card,
    // a group of sounds is shown on its own: its partner only leaves one of them out
    shapes.say.length === 1 && shapes.not.length === 1 && mouth(shapes.not[0], `Not as in “${item.not}”`),
    legend())];
}
function soundsView() {
  return [title('Sounds'), h('p.note', 'Side view: lips on the left, throat on the right. Turn on the mirror, copy the shape, then listen and say it.'), mirror.control, mirror.card, legend(), h('div.mouths', Object.keys(SHAPES).map(k => mouth(k, null, true)))];
}

/* ---------- summary ---------- */
/* ---------- rewards ---------- */
// Worked out from the progress (rewards.js): nothing extra is stored but the weekly goal.
const weekGoal = () => [3, 4, 5, 6, 7].includes(state.settings.weekGoal) ? state.settings.weekGoal : 5;
const rewardsNow = () => { const t = today(); return { streak: streakInfo(state.history, t), xp: totalXp(state.history), week: weekProgress(state.history, t, weekGoal()), badges: badges(state, LESSONS, t) }; };
function rewardOf(before, after) {
  const had = new Set(before.badges.filter(b => b.got).map(b => b.id)), fresh = after.badges.filter(b => b.got && !had.has(b.id));
  const rank = rankOf(after.xp), rankUp = rank.rank > rankOf(before.xp).rank, goalNow = after.week.reached && !before.week.reached;
  return { gained: after.xp - before.xp, xp: after.xp, rank, rankUp, fresh, goalNow, week: after.week, newFreeze: after.streak.freezes > before.streak.freezes, cheer: fresh.length > 0 || rankUp || goalNow };
}
const bar = (into, need, label) => h('div.xpbar', { role: 'progressbar', 'aria-label': label, 'aria-valuemin': 0, 'aria-valuemax': need, 'aria-valuenow': into }, h('span', { style: `width: ${Math.round(100 * into / need)}%` }));
const rankLine = xp => { const r = rankOf(xp); return h('div.rankline', h('p.rank', h('b', `Rank ${r.rank}`), ` · ${r.into} of ${r.need} XP to rank ${r.rank + 1}`), bar(r.into, r.need, `XP to rank ${r.rank + 1}`)); };
const ring = w => h('div.ring', { style: `--p: ${Math.min(100, Math.round(100 * w.done / w.goal))}%`, role: 'img', 'aria-label': `${w.done} of ${w.goal} days this week` }, h('b', `${w.done}/${w.goal}`));
const medal = b => b.kind === 'clear' ? '90%' : b.kind === 'level' ? `L${b.id.slice(5)}` : b.id.replace(/\D/g, '');
const badgeCard = b => h(`li.badge${b.got ? '.got' : ''}`, h('span.medal', { 'aria-hidden': 'true' }, medal(b)), h('b', b.name), COURSE_INFO.showVi && h('span.vi', b.vi), h('small', b.got ? `Earned ${b.got}` : b.left));
function confetti() {
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) return;
  const colours = ['#ffc800', '#0b4da2', '#14713f', '#b3261e', '#8dbcff'];
  const box = h('div.confetti', { 'aria-hidden': 'true' }, Array.from({ length: 70 }, (_, i) => h('i', { style: `left: ${Math.random() * 100}%; background: ${colours[i % 5]}; animation-delay: ${(Math.random() * 0.7).toFixed(2)}s; animation-duration: ${(2 + Math.random()).toFixed(2)}s` })));
  document.body.append(box); setTimeout(() => box.remove(), 3800);
}
function rewardsView() {
  const r = rewardsNow(), got = r.badges.filter(b => b.got).length;
  return [title('Rewards'),
    h('div.rewards',
      h('section', h('h2', 'Rank'), rankLine(r.xp), h('p.note', `${r.xp} XP in all. Each session gives 10 XP, a tenth of your score, and 5 more for the first session of the day.`)),
      h('section', h('h2', 'Streak'), h('p.streak', h('b', r.streak.days), r.streak.days === 1 ? ' day' : ' days'),
        h('p.note', { id: 'freezes' }, `Best: ${plural(r.streak.best, 'day')}. ${r.streak.freezes ? `${plural(r.streak.freezes, 'freeze')} ready.` : 'No freeze yet.'} Every 7 days you practise earn a freeze, up to 2; a missed day uses one by itself.`)),
      h('section', h('h2', 'This week'), h('div.row.goal', ring(r.week), h('p.note', `Goal: ${plural(r.week.goal, 'day')} a week. Change it in Settings.`)))),
    h('h2.badgehead', `Badges: ${got} of ${r.badges.length}`),
    h('ul.badges', { id: 'badges' }, r.badges.map(badgeCard))];
}

function summaryView() {
  const f = finished, lesson = lessonOf(f.lesson), n = streakInfo(state.history, today()).days, w = f.reward, tomorrow = dueWords(state, addDays(f.date, 1));
  if (!f.counted) return [h('section.finish', title('Session ended'), h('p', 'You tried fewer than five items, so this one doesn’t count for your streak.'), h('button.go', { type: 'button', onclick: () => begin(f.lesson) }, 'Start the lesson again'))];
  return [h('section.finish', h('p.plate', `Lesson ${lesson.id}: ${lesson.title}`), title(n > f.before.streak.days ? `${plural(n, 'day')} in a row` : 'Session complete'),
    h('dl.facts', f.score !== null && h('div', h('dt', 'Words clear'), h('dd', `${f.score}%`)), f.wpm && h('div', h('dt', 'Words per minute'), h('dd', f.wpm)), h('div', h('dt', 'Minutes'), h('dd', Math.max(1, Math.round(f.secs / 60))))),
    w && h('div.reward', { id: 'reward' }, h('p.gain', `+${w.gained} XP`), w.rankUp && h('p.alert', `New rank: Rank ${w.rank.rank}!`), rankLine(w.xp),
      w.fresh.length > 0 && [h('h2', w.fresh.length === 1 ? 'New badge' : 'New badges'), h('ul.badges', w.fresh.map(badgeCard))],
      w.newFreeze && h('p', '❄ You earned a streak freeze: a missed day won’t break your streak.'),
      w.goalNow && h('p', `Weekly goal reached: ${plural(w.week.goal, 'day')} this week.`)),
    tomorrow.length > 0 && h('div', h('h2', 'Coming back tomorrow'), h('ul.words', tomorrow.slice(0, 12).map(w => h('li', h('button', { type: 'button', onclick: e => explain(e.currentTarget, w, false) }, written(w)))))),
    h('button.go', { type: 'button', onclick: () => go('today') }, 'Back to Today'))];
}

/* ---------- lessons ---------- */
function lessonsView() {
  const best = new Map(); for (const x of state.history) best.set(x.lesson, Math.max(best.get(x.lesson) ?? -1, x.score ?? -1));
  const pick = n => { state.settings.level = n; keep(); render(); $('level' + n).focus(); };
  return [title('Lessons'),
    h('div.levels', { role: 'group', 'aria-label': 'Level' }, LEVELS.map(([n, name]) => { const all = LESSONS.filter(l => l.level === n); return h('button', { type: 'button', id: 'level' + n, 'aria-pressed': String(n === level()), onclick: () => pick(n) }, h('b', `${n}. ${name}`), h('small', `${all.filter(l => best.has(l.id)).length} of ${all.length} done`)); })),
    h('p.note', LEVELS.find(([n]) => n === level())[2], ' Today picks the next lesson of this level. You can also start any lesson here.'),
    h('ol.lessons', LESSONS.filter(l => l.level === level()).map(l => h('li', h('button', { type: 'button', onclick: () => begin(l.id) }, h('span.num', l.id), h('span', h('b', l.title), h('small', SOUNDS[l.sound].name)), h('span.mark', best.has(l.id) ? best.get(l.id) < 0 ? 'Done' : `${best.get(l.id)}%` : '')))))];
}

/* ---------- settings ---------- */
// Tells what the phone does with the voice and the microphone, and what to change if they don't work.
const checked = {};            // results of the check, kept when Settings is drawn again
/* ---------- who is learning ---------- */
// Each name in the link keeps its own progress; the progress without a name stays where it always was.
const UNNAMED = storageKey('speaking-trainer', COURSE, null);
const unnamedSessions = () => { try { return parseBackup(localStorage.getItem(UNNAMED) ?? '').history.length; } catch { return 0; } };
function personSection() {
  if (PERSON) {
    const link = personLink(PERSON, location.href), n = unnamedSessions(), canMove = !state.history.length && n > 0;
    const move = () => {
      if (!confirm(`Move the ${plural(n, 'session')} saved here without a name to ${PERSON}? Do it only if they are ${PERSON}’s: the page without a name will start again empty.`)) return;
      leaveItem(); localStorage.setItem(storageKey('speaking-trainer'), localStorage.getItem(UNNAMED)); localStorage.removeItem(UNNAMED); state = load(); render(); syncAll();
      $('personDone').textContent = `Moved ${plural(state.history.length, 'session')} to ${PERSON}.`;
    };
    return h('div.field', { id: 'person' }, h('h2', 'Who is learning'),
      h('p.note', `This page keeps ${PERSON}’s progress, settings and syncing, apart from anyone else on this device. Always open it with this link, and add it to the Home Screen from here:`),
      h('a', { href: link, id: 'myLink' }, link),
      canMove && h('p.note', `This device also has ${plural(n, 'session')} saved without a name. If they are ${PERSON}’s, move them here.`),
      canMove && h('button', { type: 'button', id: 'movePerson', onclick: move }, `Move them to ${PERSON}`),
      h('p.note', { id: 'personDone', role: 'status' }));
  }
  const out = h('p.note', { id: 'personLink' }), name = h('input', { id: 'personName', maxLength: 20, autocomplete: 'off', placeholder: 'Name, such as Lan', oninput: () => {
    const who = pickPerson('?who=' + encodeURIComponent(name.value)), link = who && personLink(who, location.href);
    out.replaceChildren(link ? h('a', { href: link }, link) : name.value.trim() ? 'Use only letters and digits, up to 20.' : '');
  } });
  return h('div.field', { id: 'person' }, h('h2', 'Learn separately'),
    h('p.note', 'Several people on this device? Give each one a link with their name. Each name keeps its own progress, settings and syncing.'),
    h('label.visually-hidden', { htmlFor: 'personName' }, 'Name'), name, out,
    h('p.note', 'The progress already on this page stays here, without a name. A person can move it to their link once, from their own page.'));
}

function checkSection() {
  const out = h('ul.advice', { id: 'checkOut', role: 'status' });
  const show = lines => out.replaceChildren(...lines.map(([en, vi]) => h('li', en, vi && COURSE_INFO.showVi ? h('small', vi) : '')));
  const report = () => {
    const v = englishVoices(), ios = iosVersion(navigator.userAgent);
    show([[`${ios ? `iOS ${ios}` : 'This device'}: ${v.length} English voice${v.length === 1 ? '' : 's'}${voice() ? `, using ${voice().name}` : ''}.`],
      checked.voice && [voiceResult(checked.voice)], checked.heard && [heardResult(checked.heard, checked.text)],
      ...advice({ english: v.length, ...checked })].filter(Boolean));
  };
  const run = async (button, job) => { button.disabled = true; try { await job(); } finally { button.disabled = false; report(); } };
  const play = h('button', { type: 'button', id: 'checkVoice', onclick: () => run(play, async () => { show([['Playing a test sentence…']]); checked.voice = await testVoice('One, two, three. Can you hear me?', voice()); }) }, 'Test the voice');
  const hear = h('button', { type: 'button', id: 'checkMic', onclick: () => run(hear, async () => { show([['Say “good morning” now…', COURSE_INFO.showVi ? 'Hãy nói “good morning” ngay bây giờ…' : '']]); const r = await testHearing(); checked.heard = r.heard; checked.text = r.text; }) }, 'Test the microphone');
  if (checked.voice || checked.heard) report();
  return h('div.field', { id: 'soundCheck' }, h('h2', 'Sound and microphone check'),
    h('p.note', 'No voice, or the app doesn’t hear you? Test each one here and follow the advice.', COURSE_INFO.showVi ? h('small', 'Không nghe tiếng, hoặc ứng dụng không nghe bạn nói? Bấm thử từng nút và làm theo hướng dẫn.') : ''),
    h('div.row', play, hear), out,
    h('details', { id: 'events' }, h('summary', 'What the voice and microphone did'),
      h('p.note', 'Recording works only once? Make two recordings in a lesson, then come back here and take a screenshot of this list.', COURSE_INFO.showVi ? h('small', 'Chỉ ghi âm được lần đầu? Ghi âm hai lần trong bài học, rồi quay lại đây và chụp màn hình danh sách này.') : ''),
      h('ol.events', events.length ? [...events].reverse().map(e => h('li', e)) : h('li', 'Nothing yet.'))));
}

function settingsView() {
  const voices = englishVoices(), s = state.settings, set = (k, v) => { s[k] = v; keep(); };
  const message = h('p.note', { role: 'status' });
  const file = h('input', { type: 'file', accept: '.json,application/json', id: 'file', onchange: async () => {
    try {
      const data = parseBackup(await file.files[0].text());
      if (anySync()) { state = merge(state, data); keep(); render(); $('status').textContent = `Added ${plural(data.history.length, 'session')} from the backup to your synced progress.`; syncAll(); return; }
      if (state.history.length && !confirm(`Replace your ${plural(state.history.length, 'session')} here with the ${data.history.length} in this backup?`)) return;
      state = data; keep(); render(); $('status').textContent = `Restored ${plural(data.history.length, 'session')}.`;
    } catch (e) { message.textContent = e.message; } finally { file.value = ''; }
  } });
  message.id = 'status';
  const download = () => { const url = URL.createObjectURL(new Blob([JSON.stringify({ ...newState(), ...state, current: null }, null, 1)], { type: 'application/json' })); h('a', { href: url, download: `speaking-trainer-${today()}.json` }).click(); setTimeout(() => URL.revokeObjectURL(url), 1000); };
  return [title('Settings'),
    h('div.field', h('label', { htmlFor: 'voice' }, 'Voice'), h('select', { id: 'voice', onchange: e => { set('voice', e.target.value); model('This is how I sound.'); } }, voices.length ? voices.map(v => h('option', { value: v.voiceURI, selected: v === voice() }, v.name.replace(/^Microsoft /, ''))) : h('option', 'No English voice found')), h('p.note', 'Voices marked Natural sound best. They need internet.')),
    h('div.field', h('label', { htmlFor: 'rate' }, 'Speed'), h('select', { id: 'rate', onchange: e => { set('rate', Number(e.target.value)); model('This is how fast I speak.'); } }, [[0.75, 'Slow'], [0.9, 'A little slower'], [1, 'Normal'], [1.15, 'Fast']].map(([v, name]) => h('option', { value: v, selected: v === rate() }, name)))),
    h('div.field', h('label.check', h('input', { type: 'checkbox', id: 'vi', checked: s.vi !== false, onchange: e => set('vi', e.target.checked) }), 'Show pronunciation tips in Vietnamese too'),
      h('label.check', h('input', { type: 'checkbox', id: 'phon', checked: s.phon !== false, onchange: e => set('phon', e.target.checked) }), 'Show phonetic spelling under words, like /tekst/'),
      h('label.check', h('input', { type: 'checkbox', id: 'face', checked: s.face !== false, onchange: e => set('face', e.target.checked) }), 'Show a face that moves its mouth with the voice')),
    h('div.field', h('label', { htmlFor: 'weekGoal' }, 'Weekly goal'), h('select', { id: 'weekGoal', onchange: e => set('weekGoal', Number(e.target.value)) }, [3, 4, 5, 6, 7].map(n => h('option', { value: n, selected: n === weekGoal() }, `${n} days a week`)))),
    checkSection(),
    azureSection(),
    personSection(),
    googleSection(),
    syncSection(),
    h('div.field', h('h2', 'Backup'), h('p.note', 'Progress is kept in this browser on this device. Clearing browsing data deletes it, so download a backup now and then.'), h('div.row', h('button', { type: 'button', id: 'download', onclick: download }, 'Download backup'), h('label.button', { htmlFor: 'file' }, 'Restore backup'), file), message),
    h('div.field', h('h2', 'Your voice and picture'), h('p.note', { id: 'privacy' }, privacy()))];
}

/* ---------- keys ---------- */
document.addEventListener('keydown', e => {
  if (!['practice', 'sounds', 'vocab', 'listen'].includes(view) || e.ctrlKey || e.metaKey || e.altKey || e.repeat || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName)) return;
  const b = document.querySelector(`[aria-keyshortcuts="${CSS.escape(e.key.toUpperCase())}"]`);
  if (b && !b.disabled) { e.preventDefault(); b.click(); }
});
addEventListener('pagehide', () => { mirror.stop(); if (session()) { leaveItem(); keep(); } });
addEventListener('storage', e => { if (e.key !== null && e.key !== storageKey('speaking-trainer')) return; leaveItem(); state = load(); quiz = null; if (view === 'practice' || view === 'summary') view = 'today'; render(); });      // another tab saved newer progress
document.title = APP_NAME;
document.head.append(h('meta', { name: 'apple-mobile-web-app-title', content: APP_NAME }));
onVoices(() => { if (view === 'settings' && !$('token')?.value && !$('azureKey')?.value) render(); });
render();

// Fetch what the other devices did: on opening, when the connection is back, and on returning after a while.
syncAll().then(() => { if (view === 'today' && (sync.status().problem || askGoogle())) render(); });
addEventListener('online', () => syncAll());
document.addEventListener('visibilitychange', () => { if (document.hidden) return; for (const x of [sync, drive]) { const s = x.status(); if (s.connected && Date.now() - s.last > 300000) x.run(); } });
