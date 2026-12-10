#!/usr/bin/env python3
"""test_image_build.py - R5-2: `build.py image --ref` builds the configuration image (config.elf, config.hex, config.map) of the
reference fixture, Spi_Config is a symbol of the ELF at flash 0x80000000, and config_layout_check.c (a _Static_assert per
field) compiles against the real structs; a wrong offset in it is a compile error. Needs clang, ld.lld and llvm-objcopy; skipped
without them. It builds, so it is not in build.py's PY_TESTS.
    python -m unittest discover -s tests -p "test_image_build.py"
"""
import argparse
import copy
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build  # noqa: E402
import check_config  # noqa: E402
import image  # noqa: E402
from variants import load_set  # noqa: E402


def have_toolchain():
    try:
        build.image_tools()
        return True
    except build.ImageToolchainMissing:
        return False


@unittest.skipUnless(have_toolchain(), "needs clang, ld.lld and llvm-objcopy")
class ImageBuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        cls.r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "build.py"), "image", "--ref", "--out", cls.tmp],
                               cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def test_builds_three_files(self):
        self.assertEqual(self.r.returncode, 0, self.r.stdout + self.r.stderr)
        for f in ("config.elf", "config.hex", "config.map"):
            self.assertGreater(os.path.getsize(os.path.join(self.tmp, f)), 0, f)

    def test_spi_config_is_at_the_flash_base(self):
        syms = image.load_elf(os.path.join(self.tmp, "config.elf")).symbols
        self.assertEqual(syms.get("Spi_Config", (None,))[0], build.IMAGE_BASE)
        self.assertIn("Spi_Devices", syms)

    def test_layout_file_matches_the_check(self):
        with open(os.path.join(self.tmp, "config_layout.json"), encoding="utf-8") as f:
            lay = json.load(f)
        dev = lay["structs"]["Spi_ExternalDeviceConfigType"]
        self.assertEqual((dev["size"], dev["fields"]["BaudrateHz"]["offset"], dev["fields"]["HwDelays"]["offset"]), (20, 8, 16))
        self.assertTrue(os.path.exists(os.path.join(self.tmp, "config_layout_check.o")), "the layout check compiled")

    def load(self, hex_path=None):
        return image.Image.load(os.path.join(self.tmp, "config.elf"), hex_path)

    def test_pointers_stay_inside_the_image_and_stubs_resolve(self):
        img = self.load()
        r = image.Reader(img.elf, img.layout)
        cfg = r.struct("Spi_ConfigType", r.resolve("Spi_Config"))
        for field in ("Channels", "Jobs", "Sequences", "Devices"):
            self.assertTrue(img.elf.contains(cfg[field]), field)
        d = img.decode(100000000)
        self.assertEqual((len(d["devices"]), len(d["channels"]), len(d["jobs"])), (3, 4, 5))
        for j in r.array("Jobs", cfg["Jobs"], cfg["JobCount"], "jobs") + r.array("Sequences", cfg["Sequences"], cfg["SequenceCount"], "seqs"):
            self.assertIn(j["EndNotification"], [v for v, _ in img.elf.symbols.values()] + [0])
            if "Channels" in j:
                self.assertTrue(img.elf.contains(j["Channels"], j["ChannelCount"]))
        notes = [v for k, (v, _) in img.elf.symbols.items() if k.startswith("Test_")]
        self.assertTrue(notes and all(img.elf.contains(a) for a in notes), "the weak stubs have addresses in the image")

    def test_elf_equals_hex_and_the_checker_is_clean(self):
        img = self.load()
        self.assertIsNone(img.compare())
        self.assertEqual(sorted(img.elf.bytes_at()), sorted(img.hex.mem))
        vs = load_set("aurix-1")
        F = check_config.check({"vs": vs, "arxml": check_config.read_arxml(build.test_arxml("aurix", None)), "snapshot": None, "image": img})
        self.assertEqual([f.title for f in F if f.severity != "ok"], [])
        self.assertTrue(any(f.area == "Image" for f in F))

    def test_a_stale_hex_fails_the_rule_at_the_changed_address(self):
        with open(os.path.join(self.tmp, "config.hex"), encoding="ascii") as f:
            text = f.read().splitlines()
        i = next(k for k, l in enumerate(text) if l[7:9] == "00")   # the first data record
        rec = bytearray(bytes.fromhex(text[i][1:-2]))
        rec[4 + 3] ^= 0x04   # one data byte
        upper = 0
        for l in text[:i]:
            if l[7:9] == "04":
                upper = int(l[9:13], 16) << 16
        addr = upper + (rec[1] << 8 | rec[2]) + 3
        text[i] = image.hex_record(0, rec[1] << 8 | rec[2], rec[4:4 + rec[0]])   # the checksum is fixed: the file is valid, only stale
        stale = os.path.join(self.tmp, "stale.hex")
        with open(stale, "w", encoding="ascii", newline="\n") as f:
            f.write("\n".join(text) + "\n")
        img = self.load(stale)
        self.assertEqual(img.compare()[0], addr)
        F = check_config.check({"vs": load_set("aurix-1"), "arxml": None, "snapshot": None, "image": img})
        f = [f for f in F if f.area == "Image"][0]
        self.assertEqual((f.severity, f.layer), ("error", "stale HEX"))
        self.assertIn("0x%08X" % addr, f.rows[0].text)

    def check_compiles(self, text, tmp):
        """Compiles a config_layout_check.c text against the structs of Spi.h; returns the compiler's result."""
        src = os.path.join(tmp, "chk.c")
        with open(src, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        return subprocess.run([build.image_tools()["clang"]] + build.IMAGE_CFLAGS + [
            "-I" + os.path.join(ROOT, "mcal", "include"), "-I" + self.gendir, "-c", src, "-o", os.path.join(tmp, "chk.o")],
            capture_output=True, encoding="utf-8", errors="replace")

    @property
    def gendir(self):   # Spi_Cfg.h of the fixture, which the build above generated
        return os.path.join(ROOT, "build", "aurix", "gen", "test")

    def test_the_layout_check_catches_drift(self):
        import gen_config
        with tempfile.TemporaryDirectory() as tmp:
            lay = gen_config.config_layout()
            self.assertEqual(self.check_compiles(gen_config.config_layout_check_c(lay), tmp).returncode, 0)
            bad = copy.deepcopy(lay)   # a wrong offset
            bad["structs"]["Spi_ExternalDeviceConfigType"]["fields"]["BaudrateHz"]["offset"] = 9
            r = self.check_compiles(gen_config.config_layout_check_c(bad), tmp)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn("offsetof(Spi_ExternalDeviceConfigType, BaudrateHz)", r.stderr)
            # a type change hidden in padding (Cpha uint8 -> uint16 keeps every offset and the struct size) is caught by the field size
            bad = copy.deepcopy(lay)
            bad["structs"]["Spi_ExternalDeviceConfigType"]["fields"]["Cpha"]["size"] = 2
            r = self.check_compiles(gen_config.config_layout_check_c(bad), tmp)
            self.assertNotEqual(r.returncode, 0)
            self.assertIn("sizeof(Spi_ExternalDeviceConfigType.Cpha)", r.stderr)

    def test_a_custom_out_keeps_other_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            keep = os.path.join(tmp, "notes.txt")
            with open(keep, "w") as f:
                f.write("mine")
            os.makedirs(os.path.join(tmp, "sub"))
            r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "build.py"), "image", "--ref", "--out", tmp],
                               cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertTrue(os.path.exists(keep) and os.path.isdir(os.path.join(tmp, "sub")))
            self.assertTrue(os.path.exists(os.path.join(tmp, "config.elf")))


class Step15Image(unittest.TestCase):
    def test_step_15_without_the_toolchain_checks_the_other_sources_and_says_so(self):
        with mock.patch.object(build, "build_image", side_effect=build.ImageToolchainMissing("no clang")):
            problems = build.check_config_step(True, "aurix-1", None)
        self.assertEqual(list(problems), [])
        self.assertIn("image skipped", problems.note)

    def test_an_image_build_failure_is_its_own_error_and_the_snapshot_still_counts(self):
        with mock.patch.object(build, "build_image", side_effect=SystemExit("ERROR linking failed:\nundefined symbol: Foo")):
            problems = build.check_config_step(True, "aurix-1", None)
        self.assertEqual(len(problems), 2, problems)   # the image error and the full-report hint; the checker still ran on ARXML and snapshot
        self.assertIn("image: cannot build the configuration image: linking failed", problems[0])

    @unittest.skipUnless(have_toolchain(), "needs clang, ld.lld and llvm-objcopy")
    def test_step_15_builds_its_own_image_and_leaves_the_default_one(self):
        keep = os.path.join(build.IMAGE_DIR, "config.elf")
        before = os.path.getmtime(keep) if os.path.exists(keep) else None
        problems = build.check_config_step(True, "aurix-1", None)
        self.assertEqual(list(problems), [])
        self.assertEqual(problems.note, "")
        self.assertTrue(os.path.exists(os.path.join(build.STEP15_IMAGE_DIR, "config.elf")))
        self.assertEqual(os.path.getmtime(keep) if os.path.exists(keep) else None, before)


class ImageToolchainMissing(unittest.TestCase):
    def test_a_missing_tool_is_skipped_with_exit_2(self):
        args = argparse.Namespace(flavor="aurix", test_mcu=None, variant="aurix-1", out=None, ref=True)
        with mock.patch.object(build.shutil, "which", lambda t: None), mock.patch.object(build.os.path, "exists", lambda p: False):
            self.assertEqual(build.cmd_image(args), 2)


if __name__ == "__main__":
    unittest.main()
