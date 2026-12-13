// Every English sound with an example and a tip in both languages. Sounds that have a mouth drawing take both from there.
import { SHAPES } from './mouth.js';

const MORE = {
  f: ['coffee', 'Rest the top teeth on the lower lip and blow.', 'Đặt răng trên lên môi dưới rồi thổi hơi.'],
  v: ['very', 'Same place as f, with your voice on. The lip tickles.', 'Cùng vị trí với f nhưng rung cổ họng, môi dưới thấy rung.'],
  w: ['week', 'Push the lips into a small circle, then open quickly. The teeth don’t touch the lip.', 'Chu môi tròn nhỏ rồi mở nhanh. Răng không chạm môi.'],
  j: ['yes', 'Start like iː and glide quickly into the vowel. The tongue doesn’t touch the roof.', 'Bắt đầu như iː rồi lướt nhanh sang nguyên âm. Lưỡi không chạm vòm miệng, đừng đọc thành d.'],
  h: ['home', 'Just breathe out, with an open mouth.', 'Chỉ thở hơi ra, miệng mở.'],
  n: ['nine', 'Tongue tip behind the top teeth as for d, but the air leaves through your nose.', 'Đầu lưỡi sau răng trên như d, nhưng hơi đi ra đằng mũi.'],
  ŋ: ['long', 'The back of the tongue presses up as for k, and the air leaves through your nose. Don’t add a g.', 'Cuống lưỡi nâng lên như k, hơi đi ra đằng mũi. Đừng thêm g ở cuối.'],
  ɡ: ['go', 'Same place as k, with your voice on.', 'Cùng vị trí với k nhưng rung cổ họng.'],
  ʒ: ['decision', 'Same place as ʃ, with your voice on.', 'Cùng vị trí với ʃ nhưng rung cổ họng.'],
  dʒ: ['job', 'Same place as tʃ, with your voice on.', 'Cùng vị trí với tʃ nhưng rung cổ họng.'],
  ʊ: ['good', 'Short and relaxed, with the lips a little round.', 'Âm ngắn, thả lỏng, môi hơi tròn.'],
  uː: ['food', 'Long, with the lips in a small circle.', 'Âm dài, môi chu tròn nhỏ.'],
  ɔː: ['call', 'Long, with round lips and the jaw half open.', 'Âm dài, môi tròn, hàm mở vừa.'],
  ɑː: ['car', 'Long. Open wide, with the tongue low and far back.', 'Âm dài. Miệng mở rộng, lưỡi thấp và lùi về sau.'],
  ʌ: ['bus', 'Short, with a relaxed mouth, half open.', 'Âm ngắn, miệng mở vừa và thả lỏng, gần như ă.'],
  ə: ['about', 'The shortest and weakest vowel. Hardly move your mouth.', 'Nguyên âm ngắn và nhẹ nhất, miệng gần như không cử động.'],
  ɜː: ['work', 'Long. Curl the tongue back while you say the vowel, for the whole sound.', 'Âm dài. Cong lưỡi về sau ngay khi đọc nguyên âm, giữ suốt cả âm.'],
  ər: ['server', 'Short and weak, with the tongue curled back.', 'Âm ngắn và nhẹ, lưỡi cong về sau.'],
  eɪ: ['day', 'Two vowels in one: glide from e to ɪ.', 'Hai âm nối liền: lướt từ e sang ɪ. Đừng dừng ở ê.'],
  aɪ: ['time', 'Open wide, then glide to ɪ.', 'Miệng mở rộng rồi lướt sang ɪ.'],
  ɔɪ: ['join', 'Start with round lips, then glide to ɪ.', 'Bắt đầu với môi tròn rồi lướt sang ɪ.'],
  aʊ: ['now', 'Open wide, then close the lips to a circle.', 'Miệng mở rộng rồi thu môi tròn lại.'],
  oʊ: ['go', 'Glide from a relaxed o to round lips.', 'Lướt từ o thả lỏng sang môi tròn. Đừng dừng ở ô.'],
};
MORE['ɜːr'] = MORE.ɜː;

const PHONES = Object.fromEntries([...Object.entries(MORE).map(([ipa, [word, en, vi]]) => [ipa, { ipa, shape: null, word, en, vi }]), ...Object.entries(SHAPES).map(([shape, { ipa, word, en, vi }]) => [ipa, { ipa, shape, word, en, vi }])]);

// Other spellings: Azure's IPA, and the letters it uses when it doesn't send IPA.
const ALSO = {
  ɹ: 'r', ɛ: 'e', ɝ: 'ɜːr', ɚ: 'ər', əɹ: 'ər', i: 'iː', u: 'uː', ɑ: 'ɑː', ɔ: 'ɔː', g: 'ɡ', ɾ: 't', ɫ: 'l', o: 'oʊ', ʤ: 'dʒ', ʧ: 'tʃ',
  aa: 'ɑː', ae: 'æ', ah: 'ʌ', ao: 'ɔː', aw: 'aʊ', ax: 'ə', ay: 'aɪ', ch: 'tʃ', dh: 'ð', eh: 'e', er: 'ɜːr', ey: 'eɪ', hh: 'h', ih: 'ɪ', iy: 'iː', jh: 'dʒ', ng: 'ŋ', ow: 'oʊ', oy: 'ɔɪ', sh: 'ʃ', th: 'θ', uh: 'ʊ', uw: 'uː', y: 'j', zh: 'ʒ',
};
export function phone(name) {
  const plain = name.replace(/[ˈˌ͡\s]/g, ''), ipa = Object.hasOwn(ALSO, plain) ? ALSO[plain] : plain;
  return Object.hasOwn(PHONES, ipa) ? PHONES[ipa] : { ipa, shape: null };
}
