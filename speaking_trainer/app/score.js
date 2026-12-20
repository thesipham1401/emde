// Compares what should have been said with what the recogniser heard. Text in, text out: knows nothing about audio.
const ONES = 'zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen'.split(' ');
const TENS = '- - twenty thirty forty fifty sixty seventy eighty ninety'.split(' ');
const ORDINALS = { '1st': 'first', '2nd': 'second', '3rd': 'third', '4th': 'fourth', '5th': 'fifth', '6th': 'sixth', '7th': 'seventh', '8th': 'eighth', '9th': 'ninth', '10th': 'tenth' };
const IRREGULAR = { "can't": 'can not', cannot: 'can not', "won't": 'will not', "let's": 'lets', your: 'you are', its: 'it is', gonna: 'going to', wanna: 'want to', okay: 'ok' };
// Words that sound the same, or differ only in spelling: the recogniser's choice says nothing about the speaker.
const SAME = new Map();
for (const group of ['two to too', 'for four fore', 'one won', 'there their', 'right write', 'board bored', 'here hear', 'no know', 'new knew', 'week weak', 'meet meat', 'wait weight', 'our hour',
  'by buy bye', 'see sea', 'seen scene', 'whole hole', 'red read', 'cash cache', 'plain plane', 'passed past', 'piece peace', 'cell sell', 'site sight cite', 'brake break', 'principle principal',
  'check cheque', 'mail male', 'some sum', 'sun son', 'would wood', 'through threw', 'where wear', 'sent cent scent', 'role roll', 'sure shore', 'color colour', 'program programme', 'center centre',
  'behavior behaviour', 'labeled labelled', 'canceled cancelled', 'gray grey', 'organize organise', 'analyze analyse', 'prioritize prioritise', 'initialize initialise', 'apologize apologise', 'criticize criticise'])
  for (const w of group.split(' ')) SAME.set(w, group.split(' ')[0]);

const FUNCTION_WORDS = new Set(('a an the and or but so if of to in on at by for from with as into than then that this these those it its is am are was were be been being do does did have has had ' +
  'will would can could should shall may might must not no i you he she we they me him her us them my your his our their there here what who when where why how which ' +
  "i'm i'll i've i'd you're you'll you've he's she's it's we're we'll we've they're they'll that's there's what's let's don't doesn't didn't isn't aren't wasn't can't won't couldn't wouldn't shouldn't haven't hasn't").split(' '));

function numberWords(n) {
  if (n < 20) return ONES[n];
  if (n < 100) return TENS[Math.floor(n / 10)] + (n % 10 ? ' ' + ONES[n % 10] : '');
  if (n < 1000) return ONES[Math.floor(n / 100)] + ' hundred' + (n % 100 ? ' ' + numberWords(n % 100) : '');
  if (n < 1e6) return numberWords(Math.floor(n / 1000)) + ' thousand' + (n % 1000 ? ' ' + numberWords(n % 1000) : '');
  if (n < 1e9) return numberWords(Math.floor(n / 1e6)) + ' million' + (n % 1e6 ? ' ' + numberWords(n % 1e6) : '');
  return String(n);
}

function tokens(text) {
  const s = String(text).toLowerCase().replace(/[’‘]/g, "'").replace(/%/g, ' percent ').replace(/(\d),(?=\d{3})/g, '$1').replace(/(\d):00\b/g, '$1').replace(/(\d):(\d\d)\b/g, '$1 $2')
    .replace(/\b([a-z])\.(?=[a-z]\b)/g, '$1').replace(/[^a-z0-9' ]+/g, ' ');
  const out = [];
  for (let w of s.split(/\s+/)) {
    w = w.replace(/^'+|'+$/g, '');
    if (!w) continue;
    if (/^\d+$/.test(w)) w = numberWords(Number(w));
    else if (Object.hasOwn(ORDINALS, w)) w = ORDINALS[w];
    else if (Object.hasOwn(IRREGULAR, w)) w = IRREGULAR[w];
    else w = w.replace(/n't$/, ' not').replace(/'m$/, ' am').replace(/'re$/, ' are').replace(/'ll$/, ' will').replace(/'ve$/, ' have').replace(/'d$/, ' would')
      .replace(/^(it|he|she|that|there|here|what|who|where|how)'s$/, '$1 is').replace(/'/g, '');
    for (const t of w.split(' ')) out.push(SAME.get(t) ?? t);
  }
  return out;
}

function editDistance(a, b) {
  let row = Array.from({ length: b.length + 1 }, (_, i) => i);
  for (let i = 1; i <= a.length; i++) {
    const next = [i];
    for (let j = 1; j <= b.length; j++) next[j] = Math.min(row[j] + 1, next[j - 1] + 1, row[j - 1] + (a[i - 1] === b[j - 1] ? 0 : 1));
    row = next;
  }
  return row[b.length];
}
const substitution = (a, b) => a === b ? 0 : 1 + 0.4 * editDistance(a, b) / Math.max(a.length, b.length);   // a similar word is the likelier partner

// Cheapest way to turn target tokens into heard tokens. Returns steps [target from, to, heard from, to, matched].
function align(t, h) {
  const best = Array.from({ length: t.length + 1 }, () => Array(h.length + 1).fill(null));
  best[0][0] = { cost: 0 };
  const offer = (i, j, pi, pj, cost, match) => { const c = best[pi][pj].cost + cost; if (!best[i][j] || c < best[i][j].cost) best[i][j] = { cost: c, pi, pj, match }; };
  for (let i = 0; i <= t.length; i++) for (let j = 0; j <= h.length; j++) {
    if (i && j) offer(i, j, i - 1, j - 1, substitution(t[i - 1], h[j - 1]), t[i - 1] === h[j - 1]);
    if (i) offer(i, j, i - 1, j, 1, false);
    if (j) offer(i, j, i, j - 1, 1, false);
    for (let n = 2; n <= 5; n++) {            // one word heard as several ("e c u"), or several as one ("testbench")
      if (i && j >= n && h.slice(j - n, j).join('') === t[i - 1]) offer(i, j, i - 1, j - n, 0, true);
      if (j && i >= n && t.slice(i - n, i).join('') === h[j - 1]) offer(i, j, i - n, j - 1, 0, true);
    }
  }
  const steps = [];
  for (let i = t.length, j = h.length; i || j;) { const b = best[i][j]; steps.unshift([b.pi, i, b.pj, j, b.match]); i = b.pi; j = b.pj; }
  return steps;
}

const withoutHundredAnd = list => list.filter((x, i) => !(x.t === 'and' && list[i - 1]?.t === 'hundred'));

export function score(target, heard) {
  const words = String(target).split(/\s+/).filter(w => /[a-z0-9]/i.test(w)).map(text => ({ text, parts: [], heard: [] }));
  const t = withoutHundredAnd(words.flatMap((w, i) => tokens(w.text).map(tok => ({ t: tok, i }))));
  const said = String(heard).split(/\s+/), from = withoutHundredAnd(said.flatMap((w, i) => tokens(w).map(tok => ({ t: tok, i })))), h = from.map(x => x.t);
  const extra = [];
  for (const [t0, t1, h0, h1, match] of align(t.map(x => x.t), h)) {
    if (t0 === t1) { extra.push(...h.slice(h0, h1)); continue; }
    for (const x of t.slice(t0, t1)) { words[x.i].parts.push(match); words[x.i].heard.push(...from.slice(h0, h1).map(y => y.i)); }
  }
  const result = words.map(w => {
    if (w.parts.every(Boolean)) return { text: w.text, status: 'ok' };
    return w.heard.length ? { text: w.text, status: 'wrong', heard: [...new Set(w.heard)].map(i => said[i].replace(/^[^\p{L}\p{N}]+|[^\p{L}\p{N}%]+$/gu, '')).join(' ') } : { text: w.text, status: 'missed' };
  });
  return { words: result, extra, pct: result.length ? Math.round(100 * result.filter(w => w.status === 'ok').length / result.length) : 0 };
}

// Minimal pairs. `heard` is the recogniser's list of guesses, likeliest first.
export function pairResult(say, not, heard) {
  if (!heard.length) return { status: 'none', heard: '' };
  const is = (guess, word) => { const g = tokens(guess), w = tokens(word).join(' '); return g.join(' ') === w || (g.length > 0 && g.every(x => x === w)); };
  const status = is(heard[0], say) ? 'ok' : is(heard[0], not) ? 'partner' : heard.slice(1).some(g => is(g, say)) ? 'close' : 'other';
  return { status, heard: status === 'ok' ? say : status === 'partner' ? not : heard[0] };
}

export function fluency(text, seconds) {
  const words = String(text).split(/\s+/).filter(w => /[a-z0-9]/i.test(w)).length;
  const fillers = (String(text).toLowerCase().match(/\b(um+|uh+|er+|erm|ah+|hm+|you know|i mean|kind of|sort of)\b/g) ?? []).length;
  return { words, wpm: words && seconds > 0 ? Math.round(words / seconds * 60) : 0, fillers };
}

export const cleanWord = w => String(w).toLowerCase().replace(/[’‘]/g, "'").replace(/^[^a-z0-9]+|[^a-z0-9]+$/g, '');
export const isFunctionWord = w => FUNCTION_WORDS.has(cleanWord(w));
// A cleaned word as it is written: days, countries, languages and names of things with their capital letter.
const CAPITAL = /^(i|i'.+|c|dan|english|python|vietnam|vietnamese|korean?|swiss|switzerland|america|australia|.+day)$/, SMALL_DAY = /^(to|yester|birth)?day$/;
export const written = w => CAPITAL.test(w) && !SMALL_DAY.test(w) ? w[0].toUpperCase() + w.slice(1) : w;
