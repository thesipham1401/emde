import { test, eq } from './harness.mjs';
import { pickCourse, pickPerson, personKey, personLink, storageKey, COURSE, PERSON } from '../app/course.js';
const memory = (m = {}) => ({ m, getItem: k => m[k] ?? null, setItem: (k, v) => { m[k] = String(v); } });

test('course: work by default, also in node', () => { eq(COURSE, 'work'); eq(pickCourse('', memory()), 'work'); });
test('course: ?course=dental is chosen and remembered', () => { const s = memory(); eq(pickCourse('?course=dental', s), 'dental'); eq(pickCourse('', s), 'dental'); eq(pickCourse('?course=work', s), 'work'); eq(pickCourse('', s), 'work'); });
test('course: an unknown course falls back to work', () => { eq(pickCourse('?course=evil', memory()), 'work'); eq(pickCourse('', memory({ 'speaking-trainer-course': 'x' })), 'work'); eq(pickCourse('', null), 'work'); });
test('course: keys of the work course are as before', () => { eq(storageKey('speaking-trainer', 'work'), 'speaking-trainer'); eq(storageKey('speaking-trainer', 'dental'), 'speaking-trainer-dental'); eq(storageKey('speaking-trainer'), 'speaking-trainer'); });
test('person: a name from the link, shown as written; anything else is nobody', () => {
  eq(pickPerson('?who=Lan'), 'Lan'); eq(pickPerson('?who=V%E1%BB%A3'), 'Vợ'); eq(pickPerson(''), null); eq(pickPerson('?who='), null);
  eq(pickPerson('?who=<b>x</b>'), null); eq(pickPerson('?who=' + 'a'.repeat(21)), null); eq(PERSON, null);
});
test('person: keys of their own, the same for “Vợ” and “vo”, and none without a person', () => {
  eq(storageKey('speaking-trainer', 'work', 'Lan'), 'speaking-trainer-p-lan'); eq(storageKey('speaking-trainer', 'dental', 'Vợ'), 'speaking-trainer-dental-p-vo');
  eq(personKey('Đức'), 'duc'); eq(storageKey('speaking-trainer', 'dental', null), 'speaking-trainer-dental');
});
test('person: each remembers their own course', () => {
  const s = memory(); eq(pickCourse('?who=Lan&course=dental', s), 'dental'); eq(pickCourse('?who=Lan', s), 'dental'); eq(pickCourse('', s), 'work'); eq(pickCourse('?who=Minh', s), 'work');
});
test('person: the link keeps the course and drops the rest', () => {
  eq(personLink('Lan', 'https://x.io/emde/?course=dental&who=Minh#a', 'dental'), 'https://x.io/emde/?course=dental&who=Lan');
  eq(personLink(null, 'https://x.io/emde/?who=Minh', 'work'), 'https://x.io/emde/'); eq(personLink('Vợ', 'http://127.0.0.1:5178/', 'work'), 'http://127.0.0.1:5178/?who=V%E1%BB%A3');
});
