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


def have_toolchain():
    try:
        build.image_tools()
        return True
    except build.ImageToolchainMissing:
        return False


def elf_symbols(path):
    """{name: value} of the symbol table of a little-endian ELF32 (minimal; Task 6's tools/image.py supersedes this reader)."""
    import struct
    with open(path, "rb") as f:
        d = f.read()
    shoff, shentsize, shnum = struct.unpack_from("<I", d, 32)[0], struct.unpack_from("<H", d, 46)[0], struct.unpack_from("<H", d, 48)[0]
    secs = [struct.unpack_from("<IIIIIIIIII", d, shoff + i * shentsize) for i in range(shnum)]
    out = {}
    for name, typ, flags, addr, off, size, link, info, align, entsize in secs:
        if typ != 2:   # SHT_SYMTAB
            continue
        stroff = secs[link][4]
        for i in range(size // 16):
            n, value, sz, inf, other, shndx = struct.unpack_from("<IIIBBH", d, off + i * 16)
            end = d.index(b"\0", stroff + n)
            out[d[stroff + n:end].decode()] = value
    return out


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
        syms = elf_symbols(os.path.join(self.tmp, "config.elf"))
        self.assertEqual(syms.get("Spi_Config"), build.IMAGE_BASE)
        self.assertIn("Spi_Devices", syms)

    def test_layout_file_matches_the_check(self):
        with open(os.path.join(self.tmp, "config_layout.json"), encoding="utf-8") as f:
            lay = json.load(f)
        dev = lay["structs"]["Spi_ExternalDeviceConfigType"]
        self.assertEqual((dev["size"], dev["fields"]["BaudrateHz"]["offset"], dev["fields"]["HwDelays"]["offset"]), (20, 8, 16))
        self.assertTrue(os.path.exists(os.path.join(self.tmp, "config_layout_check.o")), "the layout check compiled")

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


class ImageToolchainMissing(unittest.TestCase):
    def test_a_missing_tool_is_skipped_with_exit_2(self):
        args = argparse.Namespace(flavor="aurix", test_mcu=None, variant="aurix-1", out=None, ref=True)
        with mock.patch.object(build.shutil, "which", lambda t: None), mock.patch.object(build.os.path, "exists", lambda p: False):
            self.assertEqual(build.cmd_image(args), 2)


if __name__ == "__main__":
    unittest.main()
