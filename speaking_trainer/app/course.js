// Which course this page shows, and for whom. ?course=dental chooses one and is remembered on the device; without it, the last choice, else work.
// ?who=Lan: a person of their own, so that several people learn on one device without mixing; the link carries it, it isn't remembered.
// Each course and each person keeps its own progress and sync file (storageKey); the work course without a person keeps the names it always had.
const KEY = 'speaking-trainer-course';

// A name of 1 to 20 letters or digits, shown as written. Its key: lower case, without accents, so that “Vợ” and “vo” are the same person.
export function pickPerson(search) {
  const who = (new URLSearchParams(search).get('who') ?? '').trim().normalize('NFC');
  return /^[\p{L}\p{N}]{1,20}$/u.test(who) ? who : null;
}
export const personKey = who => who && who.normalize('NFD').replace(/\p{M}/gu, '').replace(/[đĐ]/g, 'd').toLowerCase();
export const PERSON = (() => { try { return pickPerson(location.search); } catch { return null; } })();     // node has no location
const forPerson = who => who ? `-p-${personKey(who)}` : '';
export const INFO = {
  work: { name: 'Speaking trainer', lines: 'Six sentences for work', showVi: false, listening: false },
  dental: { name: 'Dental English', lines: 'Six sentences for the clinic', showVi: true, listening: true },
};
export function pickCourse(search, storage, who = pickPerson(search)) {
  const asked = new URLSearchParams(search).get('course'), key = KEY + forPerson(who);
  let course = asked; try { course ??= storage?.getItem(key); } catch { /* no storage */ }
  if (!Object.hasOwn(INFO, course ?? '')) course = 'work';
  if (asked !== null) try { storage.setItem(key, course); } catch { /* remembered until the page is closed */ }
  return course;
}
export const COURSE = (() => { try { return pickCourse(location.search, localStorage, PERSON); } catch { return 'work'; } })();
export const COURSE_INFO = INFO[COURSE];
export const storageKey = (base, course = COURSE, who = PERSON) => (course === 'work' ? base : `${base}-${course}`) + forPerson(who);
// This page's address for a person (null: nobody in particular), keeping the course.
export function personLink(who, href, course = COURSE) {
  const u = new URL(href); u.hash = ''; u.search = '';
  if (course !== 'work') u.searchParams.set('course', course);
  if (who) u.searchParams.set('who', who);
  return u.href;
}
