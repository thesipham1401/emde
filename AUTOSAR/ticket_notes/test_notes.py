#!/usr/bin/env python3
"""Test cho notes.py: python test_notes.py"""
import contextlib
import io
import tempfile
import unittest
from pathlib import Path

import notes

GOOD = """---
id: T-1
opened: 2027-01-11
closed: 2027-01-19
customer: KH-01
role: support
module: [Port, Dio]
tags: [floating]
root_cause_type: [config, hw]
hours: 7
wait_days: 4
status: closed
follow_up:
---

# Input luôn đọc 0

## Root cause
Không có pull-up, cần sửa config.

## How it was found
- Hướng sai (1,5h): so source hai version
- Hướng sai: không nhớ giờ

## Ask first
- Board có đổi không?

## Lesson
Kiểm tra pull trước.

## Reuse
- [ ] Cheat sheet: input kẹt ở 0
- [ ] Scenario trong lab:
"""


class NotesTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        old, notes.HERE = notes.HERE, self.dir
        self.addCleanup(setattr, notes, "HERE", old)

    def add(self, *changes, name="n.md", encoding="utf-8"):
        text = GOOD
        for a, b in changes:
            self.assertIn(a, text)
            text = text.replace(a, b)
        path = self.dir / name
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(text.encode(encoding, "replace"))
        return notes.Note(path)

    def run_cmd(self, func, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            func(*args)
        return out.getvalue()

    def assertProblem(self, note, part):
        self.assertTrue(any(part in p for p in note.problems), note.problems)

    def test_good_note(self):
        self.assertEqual(self.add().problems, [])
        out = self.run_cmd(notes.review, "2027-01")
        self.assertIn("1 ticket, 7h làm, 4 ngày chờ", out)
        self.assertIn("Hướng sai có ghi giờ: 1.5h", out)
        self.assertIn("(Port, Dio) Board có đổi không?", out)
        self.assertIn("T-1: Cheat sheet: input kẹt ở 0", out)
        self.assertNotIn("Scenario", out)               # dòng Reuse chưa điền
        self.assertNotIn("cần bổ sung", out)

    def test_wrong_encoding_does_not_stop_the_command(self):
        self.add(name="a.md")
        for encoding in ("cp1252", "utf-16"):
            self.assertProblem(self.add(name="b.md", encoding=encoding), "UTF-8")
            self.assertIn("a.md", self.run_cmd(notes.find, ["pull"]))
            self.assertIn("b.md", self.run_cmd(notes.review, ""))

    def test_crlf_and_bom(self):
        self.assertEqual(self.add(("\n", "\r\n"), encoding="utf-8-sig").problems, [])

    def test_mistakes_are_reported(self):
        for a, b, part in (
            ("closed: 2027-01-19", "closed: 20270119", "closed"),
            ("closed: 2027-01-19", "closed: 19/01/2027", "closed"),
            ("closed: 2027-01-19", "closed: 2026-01-19", "trước opened"),
            ("closed: 2027-01-19", "closed:", "chưa có ngày closed"),
            ("hours: 7", "hours: 2d", "hours"),
            ("hours: 7", "hours:", "thiếu hours"),
            ("wait_days: 4", "wait_days: 3h", "wait_days"),
            ("status: closed", "status: Closed", "status"),
            ("status: closed", "status: watching", "follow_up"),
            ("follow_up:", "follow_up: 05/03/2027 kiểm tra", "follow_up"),
            ("follow_up:", "follow_up: kiểm tra 2027-03-05", "follow_up"),
            ("follow_up:", "follow_up: 5/3 kiểm tra", "follow_up"),
            ("follow_up:\n---\n", "follow_up:\n", "YAML"),
            ("# Input luôn đọc 0\n", "", "tiêu đề"),
            ("Không có pull-up, cần sửa config.", "<!-- gợi ý -->", "Root cause"),
            ("- Board có đổi không?", "Board có đổi không?", "Ask first"),
        ):
            with self.subTest(b):
                self.assertProblem(self.add((a, b)), part)

    def test_missing_yaml_end_with_rule_in_body(self):
        note = self.add(("follow_up:\n---\n", "follow_up:\n"), ("## Lesson", "---\n\n## Lesson"))
        self.assertProblem(note, "thiếu dòng ---")

    def test_accepted_variants(self):
        n = self.add(("hours: 7", "hours: 7,5h"), ("follow_up:", "follow_up: xem ticket #88  # chú thích"),
                     ("## Ask first\n- ", "## Ask First\n* "), ("[Port, Dio]", '["Port", Dio]'))
        self.assertEqual(n.problems, [])
        self.assertEqual((n.number("hours"), n.meta["follow_up"], n.meta["module"]),
                         (7.5, "xem ticket #88", ["Port", "Dio"]))
        self.assertEqual(n.bullets("Ask first"), ["Board có đổi không?"])

    def test_version_in_follow_up_is_not_a_date(self):
        self.assertEqual(self.add(("follow_up:", "follow_up: đọc struct noinit (từ 2.4.2)")).problems, [])

    def test_module_case_is_one_group(self):
        self.add(name="a.md")
        self.add(("[Port, Dio]", "[port]"), name="b.md")
        self.assertRegex(self.run_cmd(notes.review, ""), r"Port +2 ticket")

    def test_overdue(self):
        self.add(("status: closed", "status: workaround"), ("closed: 2027-01-19", "closed:"),
                 ("follow_up:", "follow_up: 2020-03-05 giao fix"))
        self.assertIn("QUÁ HẠN", self.run_cmd(notes.review, "2030-01"))    # hiện ở mọi tháng

    def test_find(self):
        self.add(name="2027/a.md")                                          # thư mục con
        hit = "a.md"
        for words in (["khong", "co", "pull"], ["dio"], ["0"], ["T-1"], ["A", "dio"]):
            with self.subTest(words):
                self.assertIn(hit, self.run_cmd(notes.find, words))
        for words in (["CAN"], ["closed"], ["2"], ["race"]):               # "cần", giá trị status, số trong ngày
            with self.subTest(words):
                self.assertNotIn(hit, self.run_cmd(notes.find, words))

    def test_find_ignores_template_comments(self):
        self.add(("## Lesson", "<!-- ví dụ race -->\n## Lesson"))
        self.assertNotIn("n.md", self.run_cmd(notes.find, ["race"]))

    def test_find_drops_weak_hits(self):
        self.add(name="a.md")
        self.add(("[Port, Dio]", "[Can]"), ("pull", "xyz"), name="b.md")
        out = self.run_cmd(notes.find, ["port", "dio", "pull"])
        self.assertIn("a.md", out)
        self.assertNotIn("b.md", out)

    def test_kit_files(self):
        folder = Path(notes.__file__).parent
        example = next(folder.glob("EXAMPLE-*.md"))
        self.assertEqual(notes.Note(example).problems, [])
        self.assertProblem(notes.Note(folder / "TEMPLATE.md"), "thiếu id")
        self.assertFalse([n for n in notes.load(folder) if n.path.name.startswith(("README", "TEMPLATE", "EXAMPLE"))])


if __name__ == "__main__":
    unittest.main()
