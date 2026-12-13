// Mouth drawings: a cut through the head seen from the side (facing left), and the lips seen from the front.
// tongue: the upper surface from tip to root. jaw: how far the lower jaw drops. The roof of the mouth is at about y 79 behind the teeth, 51 at its highest, 62 at the soft palate.
const REST = [[74, 108], [88, 102], [106, 97], [128, 99], [149, 118]];
const RIDGE = [[70, 80], [80, 85], [98, 90], [122, 94], [148, 114]];
const HISS = [[69, 91], [78, 83], [94, 85], [116, 90], [146, 110]];
const TEETH = [[49, 104], [62, 101], [78, 95], [98, 91], [122, 94], [148, 114]];

export const SHAPES = {
  t: { ipa: 't', word: 'seat', voice: false, air: 'stop', at: [72, 79], tongue: RIDGE, jaw: -1, lips: 'neutral', en: 'Tongue tip presses just behind the top teeth and stops the air.', vi: 'Đầu lưỡi ép sát ngay sau răng trên, chặn hơi lại.' },
  d: { ipa: 'd', word: 'road', voice: true, air: 'stop', at: [72, 79], tongue: RIDGE, jaw: -1, lips: 'neutral', en: 'Same place as t, with your voice on.', vi: 'Cùng vị trí với t nhưng rung cổ họng.' },
  s: { ipa: 's', word: 'sip', voice: false, air: 'flow', tongue: HISS, jaw: -3, lips: 'spread', en: 'Teeth nearly closed. The tongue comes close to the ridge but doesn’t touch; air hisses through.', vi: 'Hai hàm răng gần khép. Lưỡi đến gần lợi trên nhưng không chạm, hơi xì qua khe.' },
  z: { ipa: 'z', word: 'zip', voice: true, air: 'flow', tongue: HISS, jaw: -3, lips: 'spread', en: 'Same place as s, with your voice on. Your throat buzzes.', vi: 'Cùng vị trí với s nhưng rung cổ họng.' },
  k: { ipa: 'k', word: 'make', voice: false, air: 'stop', at: [136, 59], tongue: [[74, 114], [88, 106], [106, 84], [124, 60], [140, 63], [158, 100]], jaw: 3, lips: 'neutral', en: 'The back of the tongue presses against the soft palate. The tip stays down.', vi: 'Cuống lưỡi nâng lên chạm ngạc mềm, đầu lưỡi để thấp.' },
  p: { ipa: 'p', word: 'pack', voice: false, air: 'stop', at: [44, 96], tongue: REST, jaw: 0, lips: 'closed', en: 'Close both lips, then let them burst open with a puff of air.', vi: 'Mím hai môi rồi bật ra thật mạnh, có luồng hơi.' },
  b: { ipa: 'b', word: 'back', voice: true, air: 'stop', at: [44, 96], tongue: REST, jaw: 0, lips: 'closed', en: 'Lips closed as for p, with your voice on and no puff.', vi: 'Mím môi như p nhưng rung cổ họng và không bật hơi.' },
  m: { ipa: 'm', word: 'mall', voice: true, air: 'nose', tongue: REST, jaw: 0, lips: 'closed', en: 'Lips closed. The air leaves through your nose.', vi: 'Mím môi, hơi đi ra đằng mũi.' },
  th: { ipa: 'θ', word: 'think', voice: false, air: 'flow', tongue: TEETH, jaw: 8, lips: 'neutral', bite: true, en: 'Put the tongue tip lightly between the teeth and blow.', vi: 'Đặt nhẹ đầu lưỡi giữa hai hàm răng rồi thổi hơi.' },
  dh: { ipa: 'ð', word: 'this', voice: true, air: 'flow', tongue: TEETH, jaw: 8, lips: 'neutral', bite: true, en: 'Tongue between the teeth as for θ, with your voice on.', vi: 'Lưỡi giữa hai hàm răng như θ nhưng rung cổ họng.' },
  sh: { ipa: 'ʃ', word: 'ship', voice: false, air: 'flow', tongue: [[77, 86], [88, 70], [103, 63], [124, 72], [149, 104]], jaw: -2, lips: 'round', en: 'Push the lips forward. The tongue is further back than for s.', vi: 'Chu môi ra trước, lưỡi lùi về sau hơn so với s.' },
  ch: { ipa: 'tʃ', word: 'chip', voice: false, air: 'stop', at: [77, 72], tongue: [[73, 79], [82, 66], [97, 65], [122, 78], [149, 106]], jaw: -2, lips: 'round', en: 'Lips forward. The tongue stops the air first, then opens into ʃ.', vi: 'Chu môi. Lưỡi chặn hơi trước rồi mở ra thành ʃ.' },
  ee: { ipa: 'iː', word: 'sheep', voice: true, air: 'vowel', tongue: [[70, 105], [82, 81], [98, 66], [117, 66], [140, 92], [156, 128]], jaw: 1, lips: 'smile', en: 'Long. Smile; the front of the tongue is very high.', vi: 'Âm dài. Môi cười, phần trước lưỡi nâng rất cao.' },
  i: { ipa: 'ɪ', word: 'ship', voice: true, air: 'vowel', tongue: [[72, 108], [85, 91], [101, 79], [119, 80], [142, 101], [156, 130]], jaw: 6, lips: 'neutral', en: 'Short and relaxed. The tongue is a little lower and the lips don’t smile.', vi: 'Âm ngắn, thả lỏng. Lưỡi thấp hơn một chút, môi không cười.' },
  e: { ipa: 'e', word: 'bed', voice: true, air: 'vowel', tongue: [[73, 115], [87, 102], [103, 92], [121, 92], [143, 108], [156, 132]], jaw: 12, lips: 'half', en: 'Mouth half open, tongue in the middle.', vi: 'Miệng mở vừa, lưỡi ở giữa.' },
  a: { ipa: 'æ', word: 'bad', voice: true, air: 'vowel', tongue: [[73, 126], [88, 118], [106, 110], [124, 107], [144, 116], [156, 136]], jaw: 23, lips: 'wide', en: 'Drop the jaw and open wide. The tongue is low and flat.', vi: 'Hạ hàm, mở miệng rộng, lưỡi thấp và phẳng.' },
  l: { ipa: 'l', word: 'light', voice: true, air: 'flow', tongue: [[69, 81], [80, 81], [91, 92], [106, 97], [124, 95], [148, 112]], under: [76, 99], jaw: 4, lips: 'half', en: 'The tip touches behind the top teeth. Air passes along the sides of the tongue.', vi: 'Đầu lưỡi chạm sau răng trên, hơi thoát ra hai bên lưỡi.' },
  r: { ipa: 'r', word: 'right', voice: true, air: 'flow', tongue: [[78, 80], [88, 81], [96, 90], [109, 88], [126, 84], [149, 106]], under: [83, 99], jaw: 3, lips: 'round', en: 'The tip curls up but touches nothing. Lips round a little.', vi: 'Đầu lưỡi cong lên nhưng không chạm gì, môi hơi tròn.' },
};

// Which shapes to show for a word of a warm-up pair. An empty list: the word ends on its vowel, or has no extra consonant.
export function shapesFor(sound, word) {
  if (!sound.shapes) return null;
  const list = x => x === '-' ? [] : x.split('+');
  for (const [i, [a, b]] of sound.pairs.entries()) {
    const [x, y] = sound.shapes[i].split('/').map(list);
    if (word === a) return { say: x, not: y };
    if (word === b) return { say: y, not: x };
  }
  return null;
}

// A smooth closed curve through the points (Catmull-Rom).
function blob(p) {
  const n = p.length, at = i => p[(i + n) % n], f = v => v.toFixed(1);
  return `M${p[0]}` + p.map((_, i) => { const [a, b, c, d] = [at(i - 1), at(i), at(i + 1), at(i + 2)]; return `C${f(b[0] + (c[0] - a[0]) / 6)} ${f(b[1] + (c[1] - a[1]) / 6)} ${f(c[0] - (d[0] - b[0]) / 6)} ${f(c[1] - (d[1] - b[1]) / 6)} ${c[0]} ${c[1]}`; }).join('') + 'Z';
}

export function sideView(key) {
  const s = SHAPES[key], j = s.jaw, shut = s.lips === 'closed', out = s.lips === 'round' ? -8 : s.lips === 'smile' ? 3 : 0, x = 40 + out, ul = shut ? 96 : 92, ll = shut ? 96 : 101 + j;
  const [tx, ty] = s.tongue[0], nose = s.air === 'nose';
  const upper = `M70 0C58 20 30 38 26 49C24 58 38 60 46 61C45 70 ${x} 76 ${x} ${ul - 7}C${x} ${ul + 1} ${x + 13} ${ul + 2} ${x + 15} ${ul - 7}L58 79L66 79C73 80 76 74 80 66C86 54 104 49 124 53C140 57 152 63 168 65L168 200L200 200L200 0Z`;
  const nasal = nose ? 'M44 54C60 34 100 26 150 32C162 36 168 46 168 60L168 100L154 100L152 60C142 50 134 47 124 46C100 42 84 46 74 56C64 60 52 58 44 54Z' : 'M44 54C60 34 100 26 150 32C160 36 164 46 164 56C150 54 138 48 124 46C100 42 84 46 74 56C64 60 52 58 44 54Z';
  const lower = `M57 ${114 + j}C57 ${ll + 2} ${x + 14} ${ll - 1} ${x + 7} ${ll}C${x - 2} ${ll + 1} ${x - 2} ${ll + 15} ${x + 6 - out / 2} ${124 + j}C${40} ${140 + j} 44 ${156 + j} 64 ${161 + j}C92 ${166 + j} 112 176 118 200L168 200L160 172C124 164 92 ${140 + j} 70 ${122 + j}Z`;
  const tongue = blob([...s.tongue, [159, 150], [154, 180], [120, 172], [86, 142 + j], s.under ?? [tx + 11, ty + (s.bite ? 8 : 14)]]);
  const teeth = `M58 78L67 78C67 88 64 96 61 98C59 98 58 90 58 78ZM58 ${122 + j}L67 ${122 + j}C67 ${112 + j} 64 ${104 + j} 61 ${103 + j}C59 ${103 + j} 58 ${110 + j} 58 ${122 + j}Z`;
  const y = 100 + Math.max(0, j) / 2, arrow = (ax, ay) => `<path class="air" d="M${ax + 22} ${ay}H${ax}m6 -5l-6 5l6 5"/>`;
  const air = s.air === 'nose' ? '<path class="air" d="M150 78C164 62 152 42 120 37C90 35 60 46 40 62M14 78L38 63m-24 15l2 -8m-2 8l8 1"/>'
    : s.air === 'stop' ? `<path class="stop" d="M${s.at[0] - 7} ${s.at[1] - 7}l14 14m0 -14l-14 14"/>` : arrow(4, y);
  const voice = s.voice ? '<path class="voice" d="M133 186q4 -7 8 0t8 0t8 0M133 194q4 -7 8 0t8 0t8 0"/>' : '';
  return `<svg class="side" viewBox="0 0 200 200" aria-hidden="true"><path class="flesh" d="${upper}"/><path class="cavity" d="${nasal}"/>${nose ? '<path class="flesh" d="M120 50C138 50 150 66 151 92C146 96 143 92 141 84C138 70 132 60 120 56Z"/>' : ''}<path class="teeth" d="${teeth}"/><path class="tongue" d="${tongue}"/><path class="flesh" d="${lower}"/>${air}${voice}</svg>`;
}

// Half-width, half-height of the opening.
const LIPS = { closed: [27, 0], neutral: [24, 6], spread: [29, 5], smile: [33, 6], half: [25, 12], wide: [28, 20], round: [13, 8] };
export function frontView(key) {
  const s = SHAPES[key], j = s.jaw, [w, h] = LIPS[s.lips], t = s.lips === 'round' ? 10 : 8, W = w + t, cx = 50, cy = 40, id = `lips-${key}`;
  const mouth = `M${cx - w} ${cy}Q${cx} ${cy - 2 * h} ${cx + w} ${cy}Q${cx} ${cy + 2 * h} ${cx - w} ${cy}Z`;
  const outer = `M${cx - W} ${cy}C${cx - W * .6} ${cy - h - t} ${cx - 9} ${cy - h - t - 5} ${cx} ${cy - h - t - 1}C${cx + 9} ${cy - h - t - 5} ${cx + W * .6} ${cy - h - t} ${cx + W} ${cy}C${cx + W * .6} ${cy + h + t + 4} ${cx - W * .6} ${cy + h + t + 4} ${cx - W} ${cy}Z`;
  const low = h > 10 || j > 1 || s.lips === 'round' ? '' : `<rect class="teeth" x="0" y="${cy + 1}" width="100" height="20"/>`;
  const inside = h ? `<clipPath id="${id}"><path d="${mouth}"/></clipPath><path class="dark" d="${mouth}"/><g clip-path="url(#${id})">${h > 10 ? `<ellipse class="tongue" cx="${cx}" cy="${cy + h + 1}" rx="${w * .7}" ry="${h * .6}"/>` : ''}<rect class="teeth" x="0" y="${cy - 25}" width="100" height="${h > 10 ? 25 - h * .35 : 24}"/>${low}${s.bite ? `<ellipse class="tongue" cx="${cx}" cy="${cy + 4}" rx="${w * .62}" ry="5.500"/>` : ''}</g>` : `<path class="seam" d="M${cx - w} ${cy}Q${cx} ${cy + 3} ${cx + w} ${cy}"/>`;
  return `<svg class="front" viewBox="0 0 100 80" aria-hidden="true"><path class="lips" d="${outer}"/>${inside}</svg>`;
}
