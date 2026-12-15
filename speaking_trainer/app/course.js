// Which course this page shows. ?course=dental chooses one and is remembered on the device; without it, the last choice, else work.
// Each course keeps its own progress and sync file (storageKey); the work course keeps the names it always had.
const KEY = 'speaking-trainer-course';
export const INFO = {
  work: { name: 'Speaking trainer', lines: 'Six sentences for work', showVi: false, listening: false },
  dental: { name: 'Dental English', lines: 'Six sentences for the clinic', showVi: true, listening: true },
};
export function pickCourse(search, storage) {
  const asked = new URLSearchParams(search).get('course');
  let course = asked ?? storage?.getItem(KEY);
  if (!Object.hasOwn(INFO, course ?? '')) course = 'work';
  if (asked !== null) try { storage.setItem(KEY, course); } catch { /* remembered until the page is closed */ }
  return course;
}
export const COURSE = (() => { try { return pickCourse(location.search, localStorage); } catch { return 'work'; } })();     // node has no location
export const COURSE_INFO = INFO[COURSE];
export const storageKey = (base, course = COURSE) => course === 'work' ? base : `${base}-${course}`;
