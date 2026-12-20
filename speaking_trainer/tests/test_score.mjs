import { test, eq, ok } from './harness.mjs';
import { score, fluency, pairResult, isFunctionWord, cleanWord, written } from '../app/score.js';
const st = (t, h) => score(t, h).words.map(w => w.status).join(' ');

test('score: perfect sentence', () => { const r = score('The build is green.', 'the build is green'); eq(r.pct, 100); eq(r.words.map(w => w.text), ['The', 'build', 'is', 'green.']); });
test('score: a misheard word shows what was heard', () => { const r = score('I fixed the sensor', 'I fixed the center'); eq(r.words[3], { text: 'sensor', status: 'wrong', heard: 'center' }); eq(r.pct, 75); });
test('score: the misheard word is shown as it was heard, not simplified', () => {
  const heard = (t, h) => score(t, h).words.find(w => w.status === 'wrong')?.heard;
  eq(heard('sore', 'shore'), 'shore'); eq(heard('dong', 'check-up'), 'check-up'); eq(heard('the green one', 'the 20 one'), '20'); eq(heard('We go', "Don't, go!"), "Don't"); eq(heard('It is firmware', 'it is film.'), 'film');
});
test('score: a missing word does not shift the rest', () => eq(st('We need to test the new board', 'we need test the new board'), 'ok ok missed ok ok ok ok'));
test('score: extra words are reported but cost nothing', () => { const r = score('It works now', 'well it works right now'); eq(r.pct, 100); eq(r.extra, ['well', 'right']); });
test('score: a dropped ending counts as wrong', () => eq(st('The test works', 'the test work'), 'ok ok wrong'));
test('score: nothing heard', () => { eq(st('It works', ''), 'missed missed'); eq(score('It works', '').pct, 0); });
test('score: contractions match both ways', () => { eq(score("I'm sure it's fine, we don't know", 'I am sure it is fine we do not know').pct, 100); eq(score('I am sure', "I'm sure").pct, 100); eq(score("You're right", 'your right').pct, 100); });
test('score: digits match number words', () => { eq(score('It takes twenty five minutes', 'it takes 25 minutes').pct, 100); eq(score('ninety percent', '90%').pct, 100); eq(score('at nine thirty', 'at 9:30').pct, 100); eq(score('one hundred and five', '105').pct, 100); eq(score('the first test', 'the 1st test').pct, 100); });
test('score: sound-alike words are accepted', () => eq(score('Write two tests for their board', 'right too tests four there bored').pct, 100));
test('score: split and joined words match', () => { eq(score('The ECU firmware', 'the e c u firm ware').pct, 100); eq(score('The ECU', 'the E.C.U.').pct, 100); eq(score('on the test bench', 'on the testbench').pct, 100); eq(score('a follow-up call', 'a follow up call').pct, 100); });
test('score: half of a contraction is wrong, not missed', () => eq(st("We'll see", 'we see'), 'wrong ok'));
test('pair: target, partner, close, other, nothing', () => {
  eq(pairResult('ship', 'sheep', ['ship']), { status: 'ok', heard: 'ship' });
  eq(pairResult('ship', 'sheep', ['sheep', 'ship']), { status: 'partner', heard: 'sheep' });
  eq(pairResult('ship', 'sheep', ['chip', 'ship']), { status: 'close', heard: 'chip' });
  eq(pairResult('ship', 'sheep', ['shop']), { status: 'other', heard: 'shop' });
  eq(pairResult('ship', 'sheep', []), { status: 'none', heard: '' });
});
test('pair: a repeated word still counts', () => eq(pairResult('ship', 'sheep', ['ship ship']).status, 'ok'));
test('fluency: pace and fillers', () => { const f = fluency('um I think you know the test failed uh twice', 6); eq(f.words, 10); eq(f.wpm, 100); eq(f.fillers, 3); });
test('fluency: too short to measure pace', () => eq(fluency('', 0).wpm, 0));
test('words: days, countries and languages get their capital letter, other words don’t', () => { for (const w of ['Friday', 'Monday', 'Vietnamese', 'Korean', 'Switzerland', 'I']) eq(written(w.toLowerCase()), w); for (const w of ['today', 'yesterday', 'day', 'birthday', 'seat']) eq(written(w), w); });
test('words: function words and cleaning', () => { ok(isFunctionWord('The')); ok(!isFunctionWord('sensor')); eq(cleanWord('“Sensor,”'), 'sensor'); eq(cleanWord("don't."), "don't"); });
test('score: prices in millions and clock times, as a recogniser writes them', () => {
  eq(score('It costs twenty million dong.', 'it costs 20,000,000 dong').pct, 100); eq(score('one million five hundred thousand', '1,500,000').pct, 100);
  eq(score('Is three thirty okay?', 'is 3:30 okay').pct, 100); eq(score('We open at eight.', 'we open at 8:00').pct, 100);
});
