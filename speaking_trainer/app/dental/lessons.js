// Content of the dental clinic course: English for a beginner who receives, advises and looks after foreign patients.
// The learner speaks as the clinic staff; the other person is a patient. Lesson n works on the same sound as lesson n of the work course.
// Level 1 (1-15): the front desk, short phrases, with recall (Say it in English) in place of free talk. Level 2 (16-30): treatments and aftercare.
// The numbers never change: stored progress refers to them.
const talk = (question, hints, sample) => ({ question, hints, sample });
const role = (who, setup, ...lines) => ({ who, setup, turns: lines.map(([them, you]) => ({ them, you })) });

export const DENTAL_LEVELS = [[1, 'Front desk', 'Greeting patients, booking and paying: short phrases.'], [2, 'Consulting and aftercare', 'Explaining treatments, prices and care after a visit.']];

// Two clinic phrases for each sound of the work course; its word pairs and tips stay the same.
export const DENTAL_PHRASES = {
  finalT: ['Please take a seat and wait.', 'Your next visit is at eight.'],
  finalS: ['The dentist cleans your teeth.', 'She checks your gums and takes notes.'],
  finalK: ['Please come back next week.', 'Book a check-up and keep it.'],
  thin: ['Thank you, I think that is all.', 'Brush both sides of your teeth.'],
  this: ['This is the dentist, and that is the nurse.', 'They will see you there in a moment.'],
  sh: ['Please show me your insurance card.', 'She should brush after each meal.'],
  ch: ['Please choose a chair and sit down.', 'We check each tooth and each filling.'],
  z: ['Please close your eyes and relax.', 'These are the reasons it hurts.'],
  ee: ['Please keep your teeth clean.', 'We will see you in three weeks.'],
  ae: ['Can you pay by cash or card?', 'Thanks, please come back after lunch.'],
  lr: ['Please rinse and relax for a while.', 'Your filling looks really good.'],
  clusters: ['Please brush and floss every night.', 'Your crown is strong and looks great.'],
  ed: ['We cleaned and checked your teeth.', 'You booked and paid yesterday.'],
  stress: ['Your appointment is on Saturday.', 'We have a special price for implants.'],
  pb: ['Please pay at the front desk.', 'Your pain will be better tomorrow.'],
};

const LESSONS = [
  { title: 'Welcome to the clinic', sound: 'finalT',
    repeat: ['Good morning, welcome to our clinic.', 'Do you have an appointment?', 'May I have your name, please?', 'Please take a seat.', 'The dentist will see you soon.', 'Would you like some water?'],
    recall: [0, 1, 3, 4],
    role: role('Patient', 'A foreign patient comes into the clinic.', ['Hello, is this the dental clinic?', 'Yes, it is. Welcome!'], ['I have an appointment at ten.', 'Great. What is your name?'], ['My name is Anna.', 'Thank you, Anna. Please sit down.'], ['How long do I have to wait?', 'About five minutes.']) },
];
export const DENTAL_LESSONS = LESSONS.map((l, i) => ({ id: i + 1, level: i < 15 ? 1 : 2, ...l }));
