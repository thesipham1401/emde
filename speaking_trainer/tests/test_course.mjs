import { test, eq } from './harness.mjs';
import { pickCourse, storageKey, COURSE } from '../app/course.js';
const memory = (m = {}) => ({ m, getItem: k => m[k] ?? null, setItem: (k, v) => { m[k] = String(v); } });

test('course: work by default, also in node', () => { eq(COURSE, 'work'); eq(pickCourse('', memory()), 'work'); });
test('course: ?course=dental is chosen and remembered', () => { const s = memory(); eq(pickCourse('?course=dental', s), 'dental'); eq(pickCourse('', s), 'dental'); eq(pickCourse('?course=work', s), 'work'); eq(pickCourse('', s), 'work'); });
test('course: an unknown course falls back to work', () => { eq(pickCourse('?course=evil', memory()), 'work'); eq(pickCourse('', memory({ 'speaking-trainer-course': 'x' })), 'work'); eq(pickCourse('', null), 'work'); });
test('course: keys of the work course are as before', () => { eq(storageKey('speaking-trainer', 'work'), 'speaking-trainer'); eq(storageKey('speaking-trainer', 'dental'), 'speaking-trainer-dental'); eq(storageKey('speaking-trainer'), 'speaking-trainer'); });
