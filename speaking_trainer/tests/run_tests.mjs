// Usage (from speaking_trainer):  node tests/run_tests.mjs [part of a test name]
import './test_course.mjs';
import './test_score.mjs';
import './test_schedule.mjs';
import './test_store.mjs';
import './test_lessons.mjs';
import './test_mouth.mjs';
import './test_ipa.mjs';
import './test_voices.mjs';
import './test_sync.mjs';
import './test_vi.mjs';
import './test_dental.mjs';
import './test_listen.mjs';
import './test_vocab.mjs';
import './test_pictures.mjs';
import './test_assess.mjs';
import './test_server.mjs';
import { run } from './harness.mjs';
await run(process.argv[2]);
