// Plays lessons as a learner in headless Edge, and writes down what the learner sees. It has no opinions: the tester agent reads the result.
//   node tools/walk.mjs --course dental --lessons 1-5 --out C:/some/new/folder [--jobs 3]
// Each spoken item gets a typical mistake, then the right answer; the first item of a step also gets silence, before both.
// dental: a phone of 430 × 932. work: a PC of 1280 × 900. The speech is fake.
import fs from 'node:fs';
import path from 'node:path';
import { parseArgs } from 'node:util';
import { pathToFileURL } from 'node:url';
import { PACKS } from '../app/lessons.js';
import { sessionItems, warmSet } from '../app/schedule.js';
import { cleanWord, isFunctionWord } from '../app/score.js';
import { VI } from '../app/vi.js';
import { parseLessons } from './findings.mjs';

export const itemsOf = (course, lesson, review = []) => sessionItems(lesson, PACKS[course].sounds[lesson.sound], warmSet(lesson), review);

// word → the word it is confused with, from the course's word pairs
const partners = Object.fromEntries(Object.entries(PACKS).map(([course, { sounds }]) => {
  const map = new Map(); for (const s of Object.values(sounds)) if (!s.stress) for (const [a, b] of s.pairs) { if (!map.has(a)) map.set(a, b); if (!map.has(b)) map.set(b, a); }
  return [course, map];
}));
export function mistakeFor(item, course, lesson) {
  if (item.kind === 'pair') return item.not;
  const swap = partners[course], words = item.text.split(/\s+/).map(w => w.replace(/^[^\w]+|[^\w]+$/g, '')).filter(Boolean);
  const at = words.findIndex(w => swap.has(cleanWord(w))), other = () => lesson.repeat.join(' ').split(/\s+/).map(cleanWord).find(w => w && !isFunctionWord(w) && w !== cleanWord(item.text));
  if (at >= 0) return words.with(at, swap.get(cleanWord(words[at]))).join(' ');
  if (words.length < 2) return other();
  const last = words.findLastIndex(w => !isFunctionWord(w));
  return words.toSpliced(last, 1).join(' ');
}

const LEARNER = {
  dental: { width: 430, height: 932, phone: true, who: 'a beginner who works at a dental clinic, on an iPhone' },
  work: { width: 1280, height: 900, phone: false, who: 'an embedded engineer, on a PC' },
};
const IPHONE = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1';
// __skip moves the clock on, so that a free talk seems to last as long as its words need
const CLOCK = `{ const real = performance.now.bind(performance); window.__skip = 0; performance.now = () => real() + window.__skip; }`;

async function walkLesson(page, course, id, out) {
  const { js, text, click, until, shot, call, url, problems, size } = page, { phone, width, height } = LEARNER[course], lesson = PACKS[course].lessons[id - 1], meaning = t => VI[course].meaning(t) ?? null;
  const record = { course, lesson: id, title: lesson.title, level: lesson.level, items: [], errors: [] }, before = problems.length, name = `${course}-${id}`;
  const oneLine = s => s.replace(/\s*\n\s*/g, ' | ').trim(), picture = async part => { const tall = await js(`document.documentElement.scrollHeight`); await size(width, Math.min(Math.max(height, tall), 2600)); await shot(`${name}-${part}`); await size(width, height); };
  // what is on the page, without the key hints and the phonetic spelling
  const words = () => js(`(() => { const s = document.createElement('style'); s.textContent = 'kbd, rt, .phon { display: none !important }'; document.head.append(s); const t = document.querySelector('#main').innerText; s.remove(); return t; })()`);
  const answer = async (said, talk) => {
    await js(`window.__say = ${JSON.stringify(said)}; window.__endsItself = ${phone && !talk}`); await click('#record');
    if (talk) { await new Promise(r => setTimeout(r, 60)); await js(`window.__skip += ${said.split(/\s+/).length / 125 * 60000}`); }
    if (!phone || talk) { await new Promise(r => setTimeout(r, 40)); await click('#record'); }
    await until(`!document.querySelector('#record').classList.contains('on') && !document.querySelector('#record').disabled`, 'the take ends');
    return { said, feedback: oneLine(await text('#feedback')), line: talk ? null : oneLine(await js(`[...document.querySelectorAll('#line .word')].map(w => w.innerText + (w.classList.contains('wrong') ? ' [wrong: ' + (w.closest('.slot').querySelector('small')?.innerText ?? '') + ']' : w.classList.contains('missed') ? ' [missed]' : '')).join(' ')`)), score: await js(`(() => { const s = JSON.parse(localStorage.getItem(${JSON.stringify(course === 'work' ? 'speaking-trainer' : 'speaking-trainer-dental')})).current; return s.results[s.pos] ?? null; })()`) };
  };
  try {
    await call('Page.navigate', { url: 'about:blank' }); await call('Storage.clearDataForOrigin', { origin: new URL(url).origin, storageTypes: 'local_storage' });
    await call('Page.navigate', { url: `${url}?course=${course}` }); await new Promise(r => setTimeout(r, 200)); await until(`!!document.querySelector('#start')`, 'the app opens');
    await page.tab('Lessons'); await page.lesson(id); await until(`!!document.querySelector('#record')`, 'the lesson opens');
    let items = itemsOf(course, lesson), step = null;
    for (let pos = 0; pos < items.length; pos++) {
      const item = items[pos], first = item.step !== step, talk = item.kind === 'talk'; step = item.step;
      const entry = { step, text: talk ? lesson.talk.question : item.text, vi: meaning(talk ? lesson.talk.question : item.text), cue: item.cue, them: item.them, themVi: item.them && meaning(item.them), not: item.not, answers: [] };
      record.items.push(entry);
      if (first) entry.screen = await words();
      if (await js(`document.documentElement.scrollWidth > innerWidth`)) entry.sideways = true;
      if (first) entry.answers.push(await answer('', talk));
      if (!talk) entry.answers.push(await answer(mistakeFor(item, course, lesson), false));
      if (first && !talk) { entry.shot = `${name}-${step}.png`; await picture(step); }
      entry.answers.push(await answer(talk ? lesson.talk.sample : item.text, talk));
      if (talk) { entry.shot = `${name}-${step}.png`; await picture(step); }
      if (await js(`document.documentElement.scrollWidth > innerWidth`)) entry.sideways = true;
      await click('#next');
      if (pos === items.length - 1 && item.step !== 'review') items = itemsOf(course, lesson, await js(`JSON.parse(localStorage.getItem(${JSON.stringify(course === 'work' ? 'speaking-trainer' : 'speaking-trainer-dental')})).current?.review ?? []`));
    }
    await until(`!document.querySelector('#record')`, 'the summary opens'); record.summary = await words(); record.summaryShot = `${name}-summary.png`; await picture('summary');
  } catch (e) { record.errors.push('Stuck: ' + String(e.message).slice(0, 600)); try { await picture('stuck'); } catch { /* the page is gone */ } }
  record.errors.push(...problems.slice(before)); fs.writeFileSync(path.join(out, name + '.txt'), report(record, lesson, course));
  return record;
}

// One lesson as text, short enough to read in one go.
function report(r, lesson, course) {
  const meaning = t => VI[course].meaning(t) ?? '(no Vietnamese)', both = t => `${t}\n    vi: ${meaning(t)}`, out = [`LESSON ${r.course} ${r.lesson}: ${r.title} (level ${r.level}, sound ${lesson.sound})`, `Learner: ${LEARNER[course].who}`];
  out.push('', 'PAGE ERRORS: ' + (r.errors.join('\n  ') || 'none'), '', 'ROLE-PLAY SITUATION', `  ${lesson.role.who}: ${both(lesson.role.setup)}`, '', 'GRAMMAR', `  ${lesson.grammar.name}\n    vi: ${lesson.grammar.vi}\n  Frame: ${lesson.grammar.frame}\n  Example: ${both(lesson.grammar.model.text)}`);
  if (lesson.talk) out.push('', 'FREE TALK', `  ${both(lesson.talk.question)}`, ...lesson.talk.hints.map(t => `  Hint: ${both(t)}`), `  Sample: ${both(lesson.talk.sample)}`);
  let step;
  for (const i of r.items) {
    if (i.step !== step) { step = i.step; out.push('', `STEP ${step}${i.shot ? `   screenshot: ${i.shot}` : ''}`); if (i.screen) out.push('  Screen when it opens:', ...i.screen.split('\n').filter(x => x.trim()).map(x => '  | ' + x.trim())); }
    out.push(`- ${i.them ? `They say: ${i.them}\n    vi: ${i.themVi}\n  You say: ` : i.cue ? `Cue: ${i.cue}\n  You say: ` : ''}${i.text}${i.not ? ` (not ${i.not})` : ''}\n    vi: ${i.vi ?? '(no Vietnamese)'}${i.sideways ? '\n    THE PAGE SCROLLS SIDEWAYS HERE' : ''}`);
    for (const a of i.answers) out.push(`    ${a.said ? `said “${a.said}”` : 'said nothing'} → score ${a.score ?? 'none'}; feedback: ${a.feedback}${a.line && a.line.includes('[') ? `\n      marked: ${a.line}` : ''}`);
  }
  if (r.summary) out.push('', `SUMMARY   screenshot: ${r.summaryShot}`, ...r.summary.split('\n').filter(x => x.trim()).map(x => '  | ' + x.trim()));
  return out.join('\n') + '\n';
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const { values: v } = parseArgs({ options: { course: { type: 'string' }, lessons: { type: 'string' }, out: { type: 'string' }, jobs: { type: 'string', default: '3' } } });
  if (!Object.hasOwn(PACKS, v.course ?? '') || !v.lessons || !v.out) { console.error('Usage: node tools/walk.mjs --course dental|work --lessons 1-5 --out <folder> [--jobs 3]'); process.exit(2); }
  const { openBrowser } = await import('../tests/browser.mjs'), todo = parseLessons(v.lessons, v.course), { width, height, phone } = LEARNER[v.course], done = [];
  fs.mkdirSync(v.out, { recursive: true });
  const worker = async () => {          // each with a browser of its own, so that lessons can't disturb each other
    const page = await openBrowser({ shots: v.out, width, height, extra: CLOCK });
    try {
      if (phone) { await page.call('Emulation.setUserAgentOverride', { userAgent: IPHONE }); await page.call('Emulation.setTouchEmulationEnabled', { enabled: true }); }
      for (let id; (id = todo.shift());) { const r = await walkLesson(page, v.course, id, v.out); done.push(r); console.log(`${v.course} ${id}: ${r.items.length} items${r.errors.length ? `, ${r.errors.length} errors: ${r.errors[0].split('\n')[0]}` : ''}`); }
    } finally { await page.close(); }
  };
  await Promise.all(Array.from({ length: Math.min(Math.max(1, Number(v.jobs) || 1), 4, todo.length) }, worker));
  fs.writeFileSync(path.join(v.out, `walk-${v.course}.json`), JSON.stringify(done.sort((a, b) => a.lesson - b.lesson), null, 1));
  process.exit(done.every(r => r.errors.some(e => e.startsWith('Stuck'))) ? 1 : 0);
}
