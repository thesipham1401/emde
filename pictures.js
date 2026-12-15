// A picture for words that can be shown: the device's own emoji, or a small drawing for technical words and positions.
// Words that a picture would only confuse (because, depends, usually…) have none.
import { cleanWord } from './score.js';

const line = d => `<path d="${d}"/>`, accent = d => `<path class="a" d="${d}"/>`, box = (x, y, w, h, c = '') => `<rect class="${c}" x="${x}" y="${y}" width="${w}" height="${h}" rx="3"/>`, dot = (x, y, r = 4, c = 'f') => `<circle class="${c}" cx="${x}" cy="${y}" r="${r}"/>`;
const text = (s, size = 26, y = 41) => `<text x="32" y="${y}" font-size="${size}" text-anchor="middle">${s}</text>`;
const LEGS = 'M18 24H10M18 32H10M18 40H10M46 24H54M46 32H54M46 40H54M24 18V10M32 18V10M40 18V10M24 46V54M32 46V54M40 46V54';

// 64 by 64. Plain lines in the text colour; "a" is an accent line, "f" an accent fill.
export const DRAWINGS = {
  chip: line(LEGS) + box(18, 18, 28, 28) + dot(24, 24, 2.5),
  pin: line('M18 24H10M18 32H10M18 40H10M46 24H54M46 40H54M24 18V10M32 18V10M40 18V10M24 46V54M32 46V54M40 46V54') + box(18, 18, 28, 28) + '<path class="a thick" d="M46 32H59"/>',
  board: box(5, 12, 54, 40) + box(23, 23, 18, 18, 'f') + line('M23 28H13V20M23 36H13V44M41 28H51V20M41 36H51V44') + dot(13, 19, 2.5) + dot(13, 45, 2.5) + dot(51, 19, 2.5) + dot(51, 45, 2.5),
  connector: box(8, 22, 24, 20) + line('M8 32H2M32 27H40M32 37H40') + accent('M62 32H56M44 22H56V42H44V37M44 32V27M44 22V27M44 37V32'),
  buffer: [0, 1, 2, 3, 4].map(i => box(5 + i * 11, 28, 10, 16, i < 3 ? 'f' : '')).join('') + line('M10 10V22M6 18L10 23L14 18'),
  register: [0, 1, 2, 3].map(i => box(4 + i * 14, 22, 14, 20)).join('') + [1, 0, 1, 1].map((b, i) => `<text x="${11 + i * 14}" y="37" font-size="14" text-anchor="middle">${b}</text>`).join(''),
  pointer: box(5, 24, 16, 16) + box(43, 24, 16, 16, 'f') + accent('M13 32H38M33 27L38 32L33 37'),
  breakpoint: dot(12, 32, 6, 'stop') + line('M26 14H54M26 23H46M26 32H56M26 41H42M26 50H50'),
  clock: accent('M4 54H10V42H19V54H28V42H37V54H46V42H55V54H60') + dot(32, 20, 14, '') + line('M32 12V20L38 23'),
  pulse: accent('M4 46H22V18H42V46H60'),
  signal: accent('M4 32C10 8 18 8 23 32S36 56 41 32S54 8 60 32'),
  spike: accent('M4 46H26L32 8L38 46H60') + line('M4 56H60'),
  peak: line('M4 52C18 52 22 18 32 18S46 52 60 52') + dot(32, 18, 5),
  sensor: box(6, 22, 20, 20) + dot(16, 32, 4) + accent('M34 24A12 12 0 0 1 34 40M41 18A20 20 0 0 1 41 46M48 12A28 28 0 0 1 48 52'),
  motor: dot(28, 32, 20, '') + '<text x="28" y="40" font-size="22" text-anchor="middle">M</text>' + '<path class="a thick" d="M48 32H61"/>',
  fuse: box(14, 23, 36, 18) + line('M2 32H14M50 32H62') + accent('M14 32C22 24 26 40 32 32S42 24 50 32'),
  scope: box(4, 10, 56, 44) + box(9, 16, 34, 32) + accent('M11 36H17V24H25V36H33V24H41') + dot(51, 22, 3) + dot(51, 33, 3) + dot(51, 44, 3),
  probe: line('M6 58L20 44M18 38L26 46L48 24L40 16Z') + accent('M44 20C52 12 46 4 60 6'),
  layer: accent('M32 8L58 20L32 32L6 20Z') + line('M6 32L32 44L58 32M6 44L32 56L58 44'),
  module: box(6, 6, 24, 24, 'f') + box(34, 6, 24, 24) + box(6, 34, 24, 24) + box(34, 34, 24, 24),
  split: box(6, 22, 18, 20) + line('M28 32H34L42 18M34 32L42 46') + box(44, 8, 14, 16, 'f') + box(44, 40, 14, 16, 'f'),
  merge: line('M8 12C30 12 24 32 40 32M8 52C30 52 24 32 40 32') + accent('M40 32H58M52 26L58 32L52 38'),
  branch: line('M14 8V56') + accent('M14 40C14 24 46 34 46 14') + dot(14, 14, 5) + dot(14, 50, 5) + dot(46, 12, 5),
  bus: accent('M4 32H60') + box(8, 8, 14, 12) + box(42, 8, 14, 12) + box(25, 44, 14, 12) + line('M15 20V32M49 20V32M32 32V44'),
  interrupt: line('M4 44H22M42 44H60M54 38L60 44L54 50') + accent('M22 44V14H42V44M36 38L42 44L48 38'),
  limit: '<path class="stop-line" d="M4 16H60"/>' + accent('M4 54C16 54 18 26 30 26S44 34 60 28'),
  fuller: box(16, 10, 32, 44) + box(20, 14, 24, 36, 'f'), vacant: box(16, 10, 32, 44), halfway: box(16, 10, 32, 44) + box(20, 32, 24, 18, 'f'),
  thick: '<path d="M10 14V50"/><path class="a" style="stroke-width:20" d="M42 18V46"/>', thin: '<path style="stroke-width:20" d="M20 18V46"/><path class="a" style="stroke-width:2" d="M48 8V56"/>',
  big: dot(14, 46, 6, '') + dot(40, 30, 20), small: dot(42, 32, 20, '') + dot(12, 46, 6),
  long: accent('M4 24H60') + line('M4 42H22'), short: line('M4 24H60') + accent('M4 42H22'),
  steps: line('M6 56H18V44H30V32H42V20H58') + accent('M8 38L34 12M25 12H34V21'),
  under: box(14, 10, 36, 20) + dot(32, 46, 8), over: box(14, 34, 36, 20) + dot(32, 18, 8), behind: dot(42, 22, 12) + box(10, 22, 32, 32, 'cover'),
  between: box(4, 18, 14, 28) + box(46, 18, 14, 28) + dot(32, 32, 8), middle: box(6, 6, 52, 52) + dot(32, 32, 8),
  inside: box(10, 10, 44, 44) + dot(32, 34, 10), into: line('M30 12H56V52H30') + accent('M4 32H42M34 24L42 32L34 40'), outside: box(6, 16, 32, 32) + dot(52, 32, 7),
  through: line('M32 6V22M32 42V58') + accent('M4 32H60M52 24L60 32L52 40'), around: box(24, 24, 16, 16) + accent('M50 22A22 22 0 1 0 54 34M50 10V23H37'),
  left: accent('M56 32H10M24 16L8 32L24 48'), right: accent('M8 32H54M40 16L56 32L40 48'), up: accent('M32 56V10M16 24L32 8L48 24'), down: accent('M32 8V54M16 40L32 56L48 40'), back: accent('M22 10L8 24L22 38M8 24H40A14 14 0 0 1 40 52H20'),
  code: accent('M20 16L6 32L20 48M44 16L58 32L44 48') + line('M37 10L27 54'), function: text('f(x)', 25), variable: text('x = 5', 21, 39), string: text('“abc”', 22, 39), lettering: text('Aa', 34, 43),
  n0: text('0', 42, 47), n1: text('1', 42, 47), n2: text('2', 42, 47), n3: text('3', 42, 47), n4: text('4', 42, 47), n5: text('5', 42, 47), n6: text('6', 42, 47), n7: text('7', 42, 47), n8: text('8', 42, 47), n9: text('9', 42, 47), n10: text('10', 38, 46), n11: text('11', 38, 46), n12: text('12', 38, 46), n40: text('40', 38, 46), n50: text('50', 38, 46), n15: text('15', 38, 46), n20: text('20', 38, 46), n30: text('30', 38, 46), n70: text('70', 38, 46), n90: text('90', 38, 46), percent: text('%', 42, 47), tenth: text('1/10', 25),
  bin: line('M14 18H50L46 56H18Z M10 18H54M25 18V10H39V18M26 28V46M38 28V46'), pan: dot(24, 34, 18, '') + dot(24, 34, 12) + '<path class="thick" d="M42 34H62"/>', mat: box(6, 18, 52, 28, 'f') + line('M6 22H1M6 32H1M6 42H1M58 22H63M58 32H63M58 42H63'), sheet: line('M14 6H40L50 16V58H14ZM40 6V16H50M22 28H42M22 37H42M22 46H34'), shelf: line('M6 36H58M14 36V48M50 36V48') + box(12, 14, 8, 22, 'f') + box(24, 18, 8, 18) + box(36, 12, 8, 24), drain: line('M6 28H58M12 28C12 50 22 52 32 52S52 50 52 28M32 28V14C32 6 46 6 46 14') + accent('M46 20V24'), pit: line('M2 24H18V52H46V24H62') + accent('M32 6V38M25 31L32 38L39 31'), tank: box(8, 16, 48, 34) + box(11, 32, 42, 15, 'f') + line('M32 16V8H42'),
  rack: [8, 26, 44].map(y => box(8, y, 48, 14) + dot(16, y + 7, 2.5) + line(`M28 ${y + 7}H48`)).join(''),
  parallel: accent('M6 22H58M50 14L58 22L50 30') + line('M6 44H58M50 36L58 44L50 52'), filter: line('M6 10H58L38 34V54L26 48V34Z'), circle: '<circle class="a" cx="32" cy="32" r="22"/>', within: line('M10 14V50M54 14V50') + accent('M16 32H48M22 26L16 32L22 38M42 26L48 32L42 38'),
  resistor: line('M2 32H12L16 22L24 42L32 22L40 42L48 22L52 32H62'), node: line('M32 32L12 14M32 32L54 16M32 32L14 52M32 32L52 50') + dot(12, 14, 5, '') + dot(54, 16, 5, '') + dot(14, 52, 5, '') + dot(52, 50, 5, '') + dot(32, 32, 8), grid: box(6, 12, 52, 40) + line('M6 24H58M6 38H58M24 12V52M41 12V52'), bottom: box(10, 8, 44, 12) + box(10, 25, 44, 12) + box(10, 42, 44, 12, 'f'), diagram: box(22, 6, 20, 14) + box(4, 42, 20, 14) + box(40, 42, 20, 14) + accent('M32 20V31M14 42V31H50V42'), out: line('M34 12H8V52H34') + accent('M22 32H60M52 24L60 32L52 40'),
  path: line('M8 8H20V20H8ZM20 14H32V32H44') + accent('M32 32V50H44') + dot(50, 32, 4) + dot(50, 50, 4), row: [0, 1, 2, 3].map(i => dot(10 + i * 14.5, 32, 5)).join(''), window: box(8, 8, 48, 48) + line('M32 8V56M8 32H56'), switch: line('M4 40H18M46 40H60') + accent('M18 40L44 20') + dot(18, 40, 3) + dot(46, 40, 3), serial: accent('M4 32H60') + dot(12, 32) + dot(25, 32) + dot(38, 32) + dot(51, 32), channel: line('M6 14H58M6 50H58') + accent('M6 32H58M50 24L58 32L50 40'), timeline: line('M4 44H60M10 38V50M32 38V50M54 38V50') + accent('M10 26H32M27 21L32 26L27 31'),
};

// "picture: words". A name from DRAWINGS, or an emoji.
const LIST = `
chip: chip microcontroller microcontrollers embedded firmware processor controller
pin: pin pins
board: board boards hardware
connector: connector
buffer: buffer buffers
register: register registers
pointer: pointer
breakpoint: breakpoint
clock: clock
pulse: pulse
signal: signal signals
spike: spike
peak: peak
sensor: sensor sensors
motor: motor
fuse: fuse
scope: scope
probe: probe
layer: layer layers stack structure
module: module modules
split: split
merge: merge merged
branch: branch branches
bus: bus
interrupt: interrupt
limit: limit limits
fuller: full fill
vacant: empty blank
halfway: half
thick: thick
thin: thin
big: big bigger biggest large larger
small: small smaller little
long: long
short: short
steps: step steps
under: under below
over: over
behind: behind
between: between
middle: middle
inside: in
into: into
outside: outside
through: through
around: around
left: left
right: right
up: up
down: down
back: back
code: code script program software
function: function functions
variable: variable
string: strings
lettering: text wording words word
n0: zero
n1: one
n2: two
n3: three
n4: four fourth
n5: five
n6: six
n7: seven
n8: eight
n9: nine
n10: ten
n11: eleven
n12: twelve
n15: fifteen
n20: twenty
n30: thirty
n40: forty
n50: fifty
n70: seventy
n90: ninety
percent: percent
tenth: tenth
bin: bin
pan: pan
mat: mat
sheet: sheet document documents datasheet page
shelf: shelf
drain: sink
pit: pit
tank: tank
path: path
row: row
window: window
switch: switch switches
serial: serial
channel: channel
timeline: timing scheduler
💥: accident crash crashes damage disaster
➕: add added
➡️: next forward
🌇: afternoon
💬: answer answers comment comments say says discuss discussing talking opinion
👏: success clapped
📱: application phone
🛬: arrive land
📎: attach
🚗: automotive car cars drive
💾: backup save saves saved
👜: bag
🏦: bank
🛁: bath
🔋: battery
🏖️: beach
🐻: bear
🥊: beat fight
🛏️: bed
🥇: best first top
🚲: bike
🧾: bill receipt
🤏: bit
🦷: bite
🚨: urgent
🔵: blue
💔: broken broke
🐛: bug bugs debug
🏗️: build building builds built
🐂: bull
🛒: buy
🔌: cable cables plug
📞: call calling
😌: calm
💳: card
💵: cash salary money
🪑: chair seat sit sat
🔄: change changes changed changing restart restarts restarted
📊: chart figure figures
🏷️: cheap price label
🃏: cheat
✅: check checks checked done correct passed pass
🔍: checking find finds found looking review reviewed reviews search
📋: checklist list lists
🧼: clean cleaned wash
☕: coffee
🥶: cold
🧩: component part parts match matching
⚙️: configuration configure setting settings setup mechanical
🔗: connect connected link connection
🎮: control controls
📑: copied copy copies
💰: cost costs expensive
⚡: current power shock voltage
🧑‍💼: customer manager
📅: date day days daily month months schedule week weeks year years
⏰: deadline
🚚: deliver delivery
📐: design sketch
🖥️: desk display screen computer computers screens
🩺: diagnostic
🍽️: dinner dish plate dishes
🎯: goal goals targets aim
😴: doze sleep
📉: drops falls reduce reduces
📧: email emails inbox
🏁: end ended ends finish finished
❌: error errors fail fails failed fault faults wrong mistakes
🌆: evening evenings
👀: eyes look looked looks see sees watch
👪: family
⏩: fast faster
🔧: fix fixes fixed
📄: file files report reports
📁: folder
🎁: give gives giving
🥛: glass
✊: grab
🌿: grass
🟢: green
📈: grew grow grown rise rises improve improved
😁: grin
👥: group team people everyone friends everybody colleagues anybody somebody
✋: hand
😊: happy glad
🗣️: head speak speaking spoken
👂: hear listen listened listening heard
🔥: heat hot
🆘: help helps helped
👋: hi hello hey welcome
🙈: hides
⏳: hour hours wait waiting delay late
🧊: ice
💡: idea ideas solution
❗: important critical
📥: input install receive received get gets download installed
📖: instructions manual read reads reading contents
🔑: key access
🦵: knee
🎓: learn learned learning knowledge course training
💡: light lights
❤️: enjoy enjoyed lovely
📚: library study
🔒: lock protect
🔁: loop repeat repeated
🍀: luck lucky
🍱: lunch
🏬: mall
👨: man
👬: men
🧮: math sum
📏: measure measured
🧠: memory
✉️: message messages
🤝: meet meeting meetings met agree agreed
📍: place
🕒: minute minutes time
❓: question questions why what asking asked
🌅: morning
🖱️: mouse
👄: mouth
🔇: mute
🌃: night nights
📝: note write wrote notes writing writes edit written
🔢: numbers number
📖: open
🥢: pair
🎒: pack
💸: pay
🍑: peach
🫛: peas
🖊️: pen
🖼️: picture pictures
🍰: piece
💊: pill
🗓️: plan planned
▶️: play plays played run runs running start started
🙏: please thank thanks
🏆: prize
🧑‍💻: engineer engineers
🛡️: safe safety
🌧️: rained rain
🔴: red
🚀: release released
↩️: reply
🍚: rice
🤑: rich
⚠️: risk risky warning
🛣️: road street streets motorway
🪨: rock
📤: send sends sent sending
⏱️: second seconds timer microseconds
📤: share shared
🔪: sharp
🐑: sheep
✨: shine
🚢: ship shipped
👟: shoe shoes
🏪: shop
🤒: sick
😮‍💨: sigh
🪧: sign
🧦: sock
🥤: sip
🐌: slow slowly slower
😔: sorry
🍲: soup
🏎️: speed
🌀: spin
🔩: steel
🛑: stop stops stopped
💪: strength
😰: stressful nervous pressure worry worries stress crisis
🤯: terrible
🌡️: temperature
🧪: test tests tested testing tester testers
🤔: think thoughts thinking guess
🧵: thread
👔: tie
🥫: tin
🛠️: tool tools
🚦: traffic
🌳: tree
🚶: walk walked
🐕: watchdog
🌤️: weather
🤷: unknowns
🤐: quiet silent
rack: server
parallel: parallel
filter: filter
circle: circles round
within: range
😠: angry upset frustrated
🏭: factory production
⚖️: compare trade-off compared
😂: funny laughed amused
🥱: tired
🦶: foot
🗑️: waste
📢: shouted loud
✂️: cut
🧊: cooling
💍: ring
🤒: ill
🌙: tonight
🏃: hurry
🏋️: heavy
😌: relief
🤖: machine machines technology
🗨️: story
resistor: resistance
node: node
grid: table tables
bottom: bottom
diagram: diagram
out: out
🎉: celebrated celebrates congratulations
🛫: airport flight
🥩: beef
🍗: chicken
🌶️: chilli spicy
🏙️: city
🚪: door
🐟: fish
👓: glasses
🌱: herbs plants
🏨: hotel
🍋: lime
💻: laptop
🥼: lab
🍜: noodle noodles
🏢: office
🛂: passport
🥐: breakfast
🏞️: river
🏫: school
🌸: spring
😮: surprised
🏊: swim
🚕: taxi
👆: touch touches touching
🚆: train
🧳: trip
🥦: vegetables
📷: camera photo
🎫: ticket
😕: confused
😋: delicious
😀: faces
🏝️: holiday
🔊: noise
🕛: noon
⏺️: record recorded
📜: history rules
🌐: country
🎨: paint draw
🏠: house home
🍳: kitchen cooked
🍔: food
👶: kids
📰: news
🧑‍🏫: mentor presentation present presenting
🎤: interview
🦓: zoo
🌊: sea
🤕: hurt
🐍: python
🚩: flag
📹: video
🔘: button press
🦷: tooth teeth toothache cavity cavities
🪥: toothbrush brush brushing toothpaste
📅: appointment dates
💲: dollars dong
💳: credit visa mastercard
😁: smile whiter whitening
🧑‍⚕️: dentist dentists nurse hygienist
🏥: clinic
💉: injection numb
💊: medicine painkiller
🤒: fever
🥛: milk
🍵: tea
🍷: wine alcohol
🚬: smoke
🛋️: sofa
🚻: bathroom
🧾: invoice
🛡️: insurance warranty
🦴: bone
🔩: implant implants titanium
👑: crown crowns
🤰: pregnant
🩸: blood bleeding bleed
😨: scared afraid
🎵: music
🗺️: map
🏪: supermarket
🧒: children son daughter
🍬: sweets
🥣: porridge
😬: braces
🌉: bridge
🩻: jaw
🚭: smoking cigarettes
❤️: heart
🤧: pain
`;

export const PICTURES = LIST.trim().split('\n').map(l => { const i = l.indexOf(': '), id = l.slice(0, i), words = l.slice(i + 2).split(' '); return Object.hasOwn(DRAWINGS, id) || /^[a-z]/.test(id) ? { drawing: id, words } : { emoji: id, words }; });
const BY_WORD = new Map(PICTURES.flatMap(p => p.words.map(w => [w, p])));

// { svg } or { emoji }, or null for a word without a picture.
export function picture(word) {
  const p = BY_WORD.get(cleanWord(word));
  return !p ? null : p.emoji ? { emoji: p.emoji } : { svg: `<svg viewBox="0 0 64 64">${DRAWINGS[p.drawing]}</svg>` };
}
