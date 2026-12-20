// Writes app/ipa-data.js: the phonetic spelling of every word in the lessons, from CMUdict (American English).
// Run it again after changing the lessons:  node tools/make_ipa.mjs path/to/cmudict.dict   (github.com/cmusphinx/cmudict)
import fs from 'node:fs';
import { pathToFileURL } from 'node:url';
import { PACKS } from '../app/lessons.js';
import { CALLS } from '../app/dental-calls.js';
import { SHAPES } from '../app/mouth.js';
import { cleanWord } from '../app/score.js';

// Missing from CMUdict, or its first reading isn't the one used in the lessons. A slash starts a finished spelling.
const OWN = {
  breakpoint: 'B R EY1 K P OY2 N T', checksum: 'CH EH1 K S AH2 M', microcontroller: 'M AY2 K R OW0 K AH0 N T R OW1 L ER0', microcontrollers: 'M AY2 K R OW0 K AH0 N T R OW1 L ER0 Z', restarts: 'R IY0 S T AA1 R T S',
  lead: 'L IY1 D', live: 'L IH1 V', read: 'R IY1 D', use: 'Y UW1 Z', uses: 'Y UW1 Z IH0 Z', cause: 'K AO1 Z', caused: 'K AO1 Z D', cost: 'K AO1 S T', costs: 'K AO1 S T S', coffee: 'K AO1 F IY0',
  a: 'AH0', an: 'AE1 N', and: 'AE1 N D', the: 'DH AH0', acceptable: 'AH0 K S EH1 P T AH0 B AH0 L', every: 'EH1 V R IY0', family: 'F AE1 M L IY0', different: 'D IH1 F R AH0 N T', difference: 'D IH1 F R AH0 N S',
  minute: 'M IH1 N IH0 T', unit: 'Y UW1 N IH0 T', units: 'Y UW1 N IH0 T S', register: 'R EH1 JH IH0 S T ER0', registers: 'R EH1 JH IH0 S T ER0 Z', receive: 'R IH0 S IY1 V', reduces: 'R IH0 D UW1 S IH0 Z',
  perfect: 'P ER1 F IH0 K T', noticed: 'N OW1 T IH0 S T', biggest: 'B IH1 G IH0 S T', minutes: 'M IH1 N IH0 T S', limit: 'L IH1 M IH0 T', targets: 'T AA1 R G IH0 T S', until: 'AH2 N T IH1 L', email: 'IY1 M EY2 L', underestimated: '/ˌʌndərˈestɪmeɪtɪd',
  review: 'R IH0 V Y UW1', replaced: 'R IH0 P L EY1 S T', rerun: 'R IY2 R AH1 N', reload: 'R IY2 L OW1 D', thirty: 'TH ER1 T IY0',
  present: 'P R IH0 Z EH1 N T', reduce: 'R IH0 D UW1 S', unhappy: 'AH2 N HH AE1 P IY0', unknowns: 'AH2 N N OW1 N Z',
  accepted: '/əkˈseptɪd', actual: '/ˈæktʃuəl', august: '/ˈɔːɡəst', boss: '/bɔːs', comfortable: '/ˈkʌmftərbəl', uncomfortable: '/ʌnˈkʌmftərbəl', crisis: '/ˈkraɪsɪs', disagreed: '/ˌdɪsəˈɡriːd', engineers: '/ˌendʒɪˈnɪrz', even: '/ˈiːvən', excuses: '/ɪkˈskjuːsɪz', habit: '/ˈhæbɪt', honest: '/ˈɑːnɪst', limited: '/ˈlɪmɪtɪd', misbehaves: '/ˌmɪsbɪˈheɪvz', misread: '/ˌmɪsˈred', oldest: '/ˈoʊldɪst', overestimate: '/ˌoʊvərˈestɪmeɪt', practical: '/ˈpræktɪkəl', prepared: '/prɪˈperd', preparing: '/prɪˈperɪŋ', promised: '/ˈprɑːmɪst', proudest: '/ˈpraʊdɪst', remind: '/rɪˈmaɪnd', reminds: '/rɪˈmaɪndz', simplest: '/ˈsɪmplɪst', strongest: '/ˈstrɔːŋɡɪst', scheduler: '/ˈskedʒuːlər', service: '/ˈsɜːrvɪs', solid: '/ˈsɑːlɪd', underestimate: '/ˌʌndərˈestɪmeɪt', unfair: '/ʌnˈfer', unlikely: '/ʌnˈlaɪkli', unrealistic: '/ˌʌnriːəˈlɪstɪk', upset: '/ʌpˈset', whenever: '/wenˈevər', whatever: '/wʌtˈevər', offline: '/ˌɔːfˈlaɪn', restarted: '/ˌriːˈstɑːrtɪd', rewrite: '/ˌriːˈraɪt', revisit: '/ˌriːˈvɪzɪt', debug: '/ˌdiːˈbʌɡ', anybody: '/ˈenibɑːdi', negotiate: '/nɪˈɡoʊʃieɪt',
  criticise: 'K R IH1 T IH0 S AY2 Z', motorway: 'M OW1 T ER0 W EY2', practising: 'P R AE1 K T IH0 S IH0 NG', tidied: 'T AY1 D IY0 D',
  conflicts: 'K AA1 N F L IH2 K T S', agenda: 'AH0 JH EH1 N D AH0', edit: 'EH1 D IH0 T', highest: 'HH AY1 IH0 S T', lowest: 'L OW1 IH0 S T', latest: 'L EY1 T IH0 S T', longest: 'L AO1 NG G IH0 S T', limits: 'L IH1 M IH0 T S', ticket: 'T IH1 K IH0 T', tuesday: 'T UW1 Z D EY0',
  reviews: 'R IH0 V Y UW1 Z', wanted: 'W AA1 N T IH0 D', advice: 'AH0 D V AY1 S', accepts: 'AH0 K S EH1 P T S', details: 'D IY1 T EY2 L Z', services: 'S ER1 V IH0 S IH0 Z',
  chilli: 'CH IH1 L IY0', datasheet: 'D EY1 T AH0 SH IY2 T', microseconds: 'M AY1 K R OW0 S EH2 K AH0 N D Z', record: 'R IH0 K AO1 R D', recorded: 'R IH0 K AO1 R D IH0 D', close: 'K L OW1 Z', separate: 'S EH1 P R AH0 T',
  debugger: 'D IY2 B AH1 G ER0', resetting: 'R IY2 S EH1 T IH0 NG', causes: 'K AO1 Z IH0 Z', engineer: 'EH2 N JH IH0 N IH1 R', disagree: 'D IH2 S AH0 G R IY1', hardest: 'HH AA1 R D IH0 S T', notice: 'N OW1 T IH0 S', notices: 'N OW1 T IH0 S IH0 Z', promise: 'P R AA1 M IH0 S',
  received: 'R IH0 S IY1 V D', replace: 'R IH0 P L EY1 S', estimate: 'EH1 S T IH0 M EY2 T', updates: 'AH1 P D EY2 T S', sometimes: 'S AH1 M T AY2 M Z', emails: 'IY1 M EY2 L Z', enjoy: 'IH0 N JH OY1',
  outside: '/ˌaʊtˈsaɪd', overall: '/ˌoʊvərˈɔːl', online: '/ˌɑːnˈlaɪn', fifteen: '/ˌfɪfˈtiːn',
  enjoyed: 'IH0 N JH OY1 D', strength: 'S T R EH1 NG TH', usually: 'Y UW1 ZH UW0 AH0 L IY0', really: 'R IY1 L IY0', prefer: 'P R IH0 F ER1', report: 'R IH0 P AO1 R T', without: 'W IH0 DH AW1 T', update: 'AH2 P D EY1 T', updated: 'AH2 P D EY1 T IH0 D',
  flossing: 'F L AO1 S IH0 NG', abutment: 'AH0 B AH1 T M AH0 N T', emax: 'IY1 M AE2 K S', zirconia: 'Z ER0 K OW1 N IY0 AH0',
  credit: '/ˈkredɪt', dentists: '/ˈdentɪsts', deposit: '/dɪˈpɑːzɪt', medicines: '/ˈmedɪsənz', honestly: '/ˈɑːnɪstli', tourist: '/ˈtʊrɪst', families: '/ˈfæmliz', discount: '/ˈdɪskaʊnt', america: '/əˈmerɪkə', toothbrush: '/ˈtuːθbrʌʃ', porridge: '/ˈpɔːrɪdʒ', reminder: '/rɪˈmaɪndər', remove: '/rɪˈmuːv', removes: '/rɪˈmuːvz', reviewed: '/rɪˈvjuːd', hygienist: '/haɪˈdʒiːnɪst', excuse: '/ɪkˈskjuːs', wound: '/wuːnd', vietnamese: '/viˌetnəˈmiːz', korea: '/kəˈriːə', korean: '/kəˈriːən',
  udder: 'AH1 D ER0', rinsed: 'R IH1 N S T', autosar: 'AO1 T OW0 S AA2 R', bootloader: 'B UW1 T L OW2 D ER0', leds: 'EH2 L IY2 D IY1 Z', aligners: 'AH0 L AY1 N ER0 Z', thinners: 'TH IH1 N ER0 Z', toothache: 'T UW1 TH EY2 K', monday: 'M AH1 N D EY0', wednesday: 'W EH1 N Z D EY0', friday: 'F R AY1 D EY0', saturday: 'S AE1 T ER0 D EY0', nobody: 'N OW1 B AH0 D IY0', disadvantage: 'D IH2 S AH0 D V AE1 N T IH0 JH',
};
const VOWELS = { AA: 'ɑː', AE: 'æ', AO: 'ɔː', AW: 'aʊ', AY: 'aɪ', EH: 'e', EY: 'eɪ', IH: 'ɪ', IY: 'iː', OW: 'oʊ', OY: 'ɔɪ', UH: 'ʊ', UW: 'uː', AH: 'ʌ', ER: 'ɜːr' };
const CONSONANTS = { B: 'b', CH: 'tʃ', D: 'd', DH: 'ð', F: 'f', G: 'ɡ', HH: 'h', JH: 'dʒ', K: 'k', L: 'l', M: 'm', N: 'n', NG: 'ŋ', P: 'p', R: 'r', S: 's', SH: 'ʃ', T: 't', TH: 'θ', V: 'v', W: 'w', Y: 'j', Z: 'z', ZH: 'ʒ' };
const ONSETS = new Set(('S T|S P|S K|S M|S N|S L|S W|P R|P L|B R|B L|T R|T W|D R|K R|K L|K W|G R|G L|G W|F R|F L|TH R|SH R|S T R|S P R|S P L|S K R|S K W|' +
  'P Y|B Y|K Y|F Y|V Y|M Y|HH Y').split('|'));

export function arpaToIpa(arpa) {
  const p = arpa.trim().replace(/IY(\d) R\b/g, 'IH$1 R').replace(/ER0 (?=[A-Z]+\d)/g, 'AH0 R ')                                // the r moves to the next vowel: kə-rekt
    .split(' ').map(x => ({ name: x.replace(/\d/, ''), stress: /\d/.test(x) ? Number(x.at(-1)) : null })), vowels = p.flatMap((x, i) => x.stress === null ? [] : [i]);
  const out = p.map(x => x.stress === null ? CONSONANTS[x.name] : x.stress ? VOWELS[x.name] : { AH: 'ə', ER: 'ər', IY: 'i', UW: 'u' }[x.name] ?? VOWELS[x.name]);
  if (vowels.length > 1) {
    const main = vowels.findIndex(i => p[i].stress === 1);
    if (p.at(-1).name === 'IY' && p.at(-1).stress === 2) out[out.length - 1] = 'i';
    for (const [n, i] of vowels.entries()) {
      const mark = n === main ? 'ˈ' : p[i].stress === 2 && n < main - 1 ? 'ˌ' : '';         // like learners' dictionaries: none right before the main stress, or after it
      if (!mark) continue;
      let at = n ? i : 0;                                                                // the syllable takes as many consonants as can start a word
      while (n && at - 1 > vowels[n - 1] && p[at - 1].name !== 'NG' && (at === i || ONSETS.has(p.slice(at - 1, i).map(x => x.name).join(' ')))) at--;
      out[at] = mark + out[at];
    }
  }
  return out.join('');
}

// Every English text of both courses and of the phone calls.
export const learnerTexts = () => [
  ...Object.values(PACKS).flatMap(({ lessons, sounds }) => [
    ...lessons.flatMap(l => [...l.repeat, l.role.setup, ...l.role.turns.flatMap(t => [t.them, t.you]), ...(l.talk ? [l.talk.question, ...l.talk.hints, l.talk.sample] : []), l.grammar.model.text, ...l.grammar.drills.map(d => d.text)]),
    ...Object.values(sounds).flatMap(s => [...s.phrases, ...s.pairs.flatMap(p => s.stress ? [p[0]] : p)])]),
  ...CALLS.flatMap(c => c.lines.map(([, en]) => en)), ...Object.values(SHAPES).map(s => s.word)];

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const dict = new Map();
  for (const line of fs.readFileSync(process.argv[2], 'utf8').split(/\r?\n/)) { const m = line.replace(/ #.*/, '').match(/^([^\s(]+) (.+)$/); if (m) dict.set(m[1], m[2]); }
  const lines = learnerTexts();
  const words = [...new Set(lines.flatMap(l => l.split(/\s+/)).flatMap(w => cleanWord(w).split('-')).filter(Boolean))].sort(), missing = [];
  const rows = words.map(w => {
    let arpa = Object.hasOwn(OWN, w) ? OWN[w] : dict.get(w);
    if (!arpa) { missing.push(w); return null; }
    if (/e[sd]$/.test(w) && w !== 'hundred') arpa = arpa.replace(/AH0 (Z|D)$/, 'IH0 $1');     // tested, closes
    if (/ag|edg/.test(w)) arpa = arpa.replace(/AH0 JH/, 'IH0 JH');                             // message, knowledge
    return `  ${JSON.stringify(w)}: '${arpa.startsWith('/') ? arpa.slice(1) : arpaToIpa(arpa)}',`;
  }).filter(Boolean);
  if (missing.length) { console.error('No pronunciation for: ' + missing.join(', ') + '\nAdd them to OWN.'); process.exit(1); }
  fs.writeFileSync(new URL('../app/ipa-data.js', import.meta.url), `// Made by tools/make_ipa.mjs; don't edit. From CMUdict, copyright (C) 1993-2015 Carnegie Mellon University, see licenses/cmudict.txt.\nexport const IPA = {\n${rows.join('\n')}\n};\n`);
  console.log(`${rows.length} words written`);
}
