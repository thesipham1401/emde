import { test, eq, ok } from './harness.mjs';
import { transcribe } from '../app/ipa.js';
import { arpaToIpa } from '../tools/make_ipa.mjs';
import { LESSONS, SOUNDS, PACKS } from '../app/lessons.js';
import { SHAPES } from '../app/mouth.js';
const say = t => transcribe(t).join(' ');

test('ipa: conversion and stress marks', () => {
  eq(arpaToIpa('T EH1 K S T'), 'tekst'); eq(arpaToIpa('D IH0 V EH1 L AH0 P'), 'dɪˈveləp'); eq(arpaToIpa('AO2 T AH0 M OW1 T IH0 V'), 'ˌɔːtəˈmoʊtɪv');
  eq(arpaToIpa('IH0 K S P L EY1 N'), 'ɪkˈspleɪn'); eq(arpaToIpa('B AE1 K AH2 P'), 'ˈbækʌp'); eq(arpaToIpa('W ER1 K T'), 'wɜːrkt'); eq(arpaToIpa('S EH1 N S ER0'), 'ˈsensər'); eq(arpaToIpa('HH AE1 P IY0'), 'ˈhæpi');
});
test('ipa: every word the learner sees has one', () => {
  const lines = [...LESSONS.flatMap(l => [...l.repeat, ...l.role.turns.flatMap(t => [t.you, t.them]), l.talk.sample, l.talk.question, ...l.talk.hints]), ...[SOUNDS, PACKS.dental.sounds].flatMap(x => Object.values(x)).flatMap(s => [...s.phrases, ...s.pairs.flatMap(p => s.stress ? [p[0]] : p)]), ...Object.values(SHAPES).map(s => s.word), ...[...PACKS.work.lessons, ...PACKS.dental.lessons].flatMap(l => [l.grammar.model, ...l.grammar.drills].map(d => d.text))];
  for (const l of lines) { const r = transcribe(l); eq(r.length, l.split(/\s+/).length, l); r.forEach((x, i) => ok(x, `${l}: ${l.split(/\s+/)[i]}`)); }
});
test('ipa: the dictionary agrees with the mouth drawings', () => { for (const [k, s] of Object.entries(SHAPES)) ok(say(s.word).includes(s.ipa), `${k}: ${s.word} ${say(s.word)} has no ${s.ipa}`); });
test('ipa: light forms inside a sentence, full forms alone and at the end', () => { eq(say('I need to test it for you'), 'aɪ niːd tə test ɪt fər juː'); eq(say('to'), 'tuː'); eq(say('What is it for?'), 'wʌt ɪz ɪt fɔːr'); });
test('ipa: full forms before a pause in the middle of a text', () => { eq(say('What is it for? I need it'), 'wʌt ɪz ɪt fɔːr aɪ niːd ɪt'); eq(say('if you can, call'), 'ɪf juː kæn kɔːl'); });
test('ipa: the changes before a vowel', () => { eq(say('the test'), 'ðə test'); eq(say('the end'), 'ði end'); });
test('ipa: words with two readings', () => {
  eq(say('kept a record'), 'kept ə ˈrekərd'); eq(say('I will record it'), 'aɪ wɪl rɪˈkɔːrd ɪt'); eq(say('this estimate'), 'ðɪs ˈestɪmət');
  eq(say('live'), 'lɪv'); eq(say('lead'), 'liːd'); eq(say('read'), 'riːd'); eq(transcribe('before we use it')[2], 'juːz'); eq(transcribe('get used to it')[1], 'juːst'); eq(transcribe('I have not used it')[3], 'juːzd');
  eq(transcribe('give you an update on it')[3], 'ˈʌpdeɪt'); eq(transcribe('its reset value')[1], 'ˈriːset');
});
test('ipa: -ed and -es endings', () => { eq(say('tested'), 'ˈtestɪd'); eq(say('worked'), 'wɜːrkt'); eq(say('closes'), 'ˈkloʊzɪz'); });
test('ipa: as in a learner’s dictionary', () => { for (const [w, p] of Object.entries({ misread: 'ˌmɪsˈred', engineers: 'ˌendʒɪˈnɪrz', conflicts: 'ˈkɑːnflɪkts', record: 'rɪˈkɔːrd', separate: 'ˈseprət', latest: 'ˈleɪtɪst', tuesday: 'ˈtuːzdeɪ', datasheet: 'ˈdeɪtəʃiːt', correct: 'kəˈrekt', arrive: 'əˈraɪv', interrupt: 'ˌɪntəˈrʌpt', configuration: 'kənˌfɪɡjəˈreɪʃən', perfect: 'ˈpɜːrfɪkt', important: 'ɪmˈpɔːrtənt', review: 'rɪˈvjuː', library: 'ˈlaɪbreri', thirty: 'ˈθɜːrti', probably: 'ˈprɑːbəbli', noticed: 'ˈnoʊtɪst', biggest: 'ˈbɪɡɪst', email: 'ˈiːmeɪl', until: 'ʌnˈtɪl', underestimated: 'ˌʌndərˈestɪmeɪtɪd', update: 'ʌpˈdeɪt', understand: 'ˌʌndərˈstænd', engineer: 'ˌendʒɪˈnɪr', present: 'prɪˈzent', reduce: 'rɪˈduːs', unhappy: 'ʌnˈhæpi', unknowns: 'ʌnˈnoʊnz', languages: 'ˈlæŋɡwɪdʒɪz', sometimes: 'ˈsʌmtaɪmz', outside: 'ˌaʊtˈsaɪd', updates: 'ˈʌpdeɪts', estimate: 'ˈestɪmeɪt', disagree: 'ˌdɪsəˈɡriː', debugger: 'diːˈbʌɡər', 'don’t': 'doʊnt', hear: 'hɪr', here: 'hɪr' })) eq(say(w), p); });
test('ipa: unknown words give nothing, not a guess', () => eq(transcribe('xyzzy'), [null]));
