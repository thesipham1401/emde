#!/usr/bin/env python3
"""test_detlog.py - tools/detlog.py on made-up memory dumps, and its names against det/Det.c. Run:
    python tests/test_detlog.py
"""
import contextlib
import io
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import detlog  # noqa: E402

LAYOUT = 1 << 24 | 6 << 16 | 2 << 8 | 3   # 6 slots, 2 kept, 3 boots
CSV = os.path.join(ROOT, "tools", "detlog_names.csv")


def dump(errors, boots=((1, 0x10000, 7),), order="<", layout=LAYOUT, boot=None):
    """errors: (seq, boot, module, instance, kind, api, error, first, last, count)"""
    top = boot if boot is not None else max(b[0] for b in boots)
    words = [detlog.MAGIC, layout, 100000, top, top ^ 0xFFFFFFFF]
    for i in range(layout & 0xFF):
        words += [*boots[i], detlog.check(layout, boots[i])] if i < len(boots) else [0xDEADBEEF] * 4
    for i in range(layout >> 16 & 0xFF):
        if i < len(errors):
            seq, b, module, inst, kind, api, error, first, last, count = errors[i]
            v = (seq, b, module << 16 | inst << 8 | kind, api << 8 | error, first)
            words += [*v, detlog.check(layout, v), last, count]
        else:
            words += [0x12345678] * 8
    return struct.pack("%s%dI" % (order, len(words)), *words)


HANG = (1, 1, 83, 0, 2, 0x10, 0x5A, 50, 12345, 9)


class DetLogTool(unittest.TestCase):
    def run_tool(self, data, *args):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "dump.bin")
            with open(path, "wb") as f:
                f.write(data)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                code = detlog.main([path, *args])
            return code, out.getvalue()

    def test_both_byte_orders(self):
        for order in "<>":
            code, out = self.run_tool(dump([HANG], order=order))
            self.assertEqual(code, 0)
            self.assertRegex(out, r"1 +1 +0\.005 s +1\.234 s +9 +runtime +Spi +Spi_MainFunction_Handling +SPI_E_HARDWARE_ERROR")
            self.assertIn("PORST", out)

    def test_inside_a_larger_dump_at_any_offset(self):
        rnd = random.Random(1)
        for offset in (0, 4, 1000, 4097):
            code, out = self.run_tool(rnd.randbytes(offset) + dump([HANG]) + rnd.randbytes(500))
            self.assertEqual((code, out.count("SPI_E_HARDWARE_ERROR")), (0, 1))

    def test_two_cores(self):
        out = self.run_tool(dump([HANG]) + dump([]))[1]
        self.assertIn("log 1, at offset 0x0", out)
        self.assertIn("log 2", out)

    def test_no_log(self):
        magic = struct.pack("<I", detlog.MAGIC)
        for data in (b"", b"\0" * 5000, magic, magic * 50, dump([HANG])[:-4]):
            code, out = self.run_tool(data)
            self.assertEqual(code, 1)
            self.assertIn("no DET log", out)

    def test_damaged_entries_are_left_out(self):
        data = bytearray(dump([HANG, (2, 1, 120, 0, 1, 0, 10, 1, 1, 1)]))
        data[4 * (detlog.HEADER + 3 * detlog.BOOT)] ^= 1   # Seq of the first entry
        out = self.run_tool(bytes(data))[1]
        self.assertNotIn("SPI_E_HARDWARE_ERROR", out)
        self.assertIn("DIO_E_PARAM_INVALID_CHANNEL_ID", out)

    def test_order_gap_and_unknown_names(self):
        out = self.run_tool(dump([(9, 2, 300, 1, 1, 0x21, 0x22, 0, 0, 1), HANG], boots=((2, 0xFFFFFFFF, 7), (1, 0x10000, 7))))[1]
        self.assertLess(out.index("Spi_Main"), out.index("module 300/1"))
        self.assertIn("2 different errors, 7 more were overwritten", out)
        self.assertRegex(out, r"module 300/1 +0x21 +0x22")
        self.assertIn("not recorded", out)

    def test_damaged_header(self):
        data = bytearray(dump([HANG]))
        data[16] ^= 1
        out = self.run_tool(bytes(data))[1]
        self.assertIn("boot ?", out)
        self.assertIn("SPI_E_HARDWARE_ERROR", out)

    def test_other_build(self):
        self.assertIn("not your build", self.run_tool(dump([]), "--elf-build", "8")[1])
        self.assertNotIn("not your build", self.run_tool(dump([]), "--elf-build", "7")[1])

    def test_own_names(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "n.csv")
            with open(path, "w", encoding="utf-8-sig") as f:
                f.write("module,kind,id,name\n255,module,0,Ext\n255,error,0x01,EXT_E_UNINIT\n")
            self.assertRegex(self.run_tool(dump([(1, 1, 255, 0, 1, 2, 1, 0, 0, 1)]), "--names", path)[1], r"Ext +0x02 +EXT_E_UNINIT")

    @unittest.skipUnless(shutil.which("clang"), "clang not found")
    def test_target_configuration_compiles(self):
        """det/target/DetLog_Cfg.h with stand-ins for the two iLLD headers, for a little and a big endian 32-bit target. It shows
        that nothing of the lab is needed; it does not show that the settings are right for a real project."""
        with tempfile.TemporaryDirectory() as d:
            for name, text in {
                "IfxStm_reg.h": "typedef struct { struct { unsigned int U; } TIM4; } Stm; extern volatile Stm MODULE_STM0;\n",
                "IfxCpu.h": "#include \"Std_Types.h\"\nboolean IfxCpu_disableInterrupts(void); void IfxCpu_restoreInterrupts(boolean enabled);\n",
            }.items():
                with open(os.path.join(d, name), "w", encoding="utf-8") as f:
                    f.write(text)
            for name in ("DetLog.c", "DetLog.h"):   # a copy, or the #include would find the lab's DetLog_Cfg.h next to it
                shutil.copy(os.path.join(ROOT, "det", name), d)
            shutil.copy(os.path.join(ROOT, "det", "target", "DetLog_Cfg.h"), d)
            for target in ("arm-none-eabi", "armeb-none-eabi"):
                r = subprocess.run(["clang", "--target=" + target, "-std=c99", "-ffreestanding", "-Wall", "-Wextra", "-Wpedantic",
                                    "-Werror", "-Os", "-I" + d, "-I" + os.path.join(ROOT, "mcal", "include"), "-c",
                                    os.path.join(d, "DetLog.c"), "-o", os.path.join(d, "DetLog.o")], capture_output=True,
                                   encoding="utf-8", errors="replace")
                self.assertEqual(r.returncode, 0, r.stderr)

    def test_names_equal_det_c(self):
        with open(os.path.join(ROOT, "det", "Det.c"), encoding="utf-8") as f:
            text = f.read()
        pairs = {(int(m), int(i, 16), n) for m, i, n in re.findall(r'\{ (\d+)u, (0x[0-9A-F]+)u, "(\w+)" \}', text)}
        names = detlog.load_names([CSV])
        self.assertEqual({(m, i, n) for (k, m, i), n in names.items() if k in ("api", "error")}, pairs)
        self.assertEqual({(m, n) for (k, m, i), n in names.items() if k == "module"},
                         {(int(m), n) for m, n in re.findall(r'case (\d+)u:\s+return "(\w+)"', text)})


if __name__ == "__main__":
    unittest.main()
