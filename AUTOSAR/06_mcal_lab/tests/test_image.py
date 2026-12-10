#!/usr/bin/env python3
"""test_image.py - tools/image.py and the image source of tools/check_config.py (R5-2). Hermetic: an ELF32 (little- and
big-endian) and an Intel HEX are built here from bytes; the configuration image is written from the generator's own numbers
(the structs of config_layout.json), so the checker's image rules run without a toolchain. The tests on a real built image
(pointers, stubs, a stale HEX) are in test_image_build.py, which builds. Run:
    python tests/test_image.py
"""
import copy
import os
import struct
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import check_config as cc  # noqa: E402
import gen_config  # noqa: E402
import image  # noqa: E402
from variants import load_set  # noqa: E402

ARXML = os.path.join(ROOT, "tests", "config", "aurix", "Mcal.arxml")
VS = load_set("aurix-1")
BASE_MODULES = gen_config.read_arxml(ARXML)
LAYOUT = gen_config.config_layout()
BASE = 0x80000000
TCAN, PAIR, CDEV = "TCAN2451", "L9966 A/B", "L9966 C"


# ----------------------------------------------------------------------------- builders
def make_elf(sections, symbols, big=False, shstr=True):
    """An ELF32 with the sections [(name, address, bytes)] (SHF_ALLOC | PROGBITS), a .symtab/.strtab of {name: (value, size)} and
    a .shstrtab. Section headers only (no program headers)."""
    e = ">" if big else "<"
    body = b""
    secs = [(0, 0, 0, 0, 0, 0, 0, 0, 0, 0)]   # the null section
    names = b"\0"
    pos = 52
    sh = []   # (name, type, flags, addr, data, link, entsize)
    for n, a, d in sections:
        sh.append((n, 1, 2, a, d, 0, 0))
    strtab = b"\0"
    syms = struct.pack(e + "IIIBBH", 0, 0, 0, 0, 0, 0)
    for n, (v, sz) in symbols.items():
        syms += struct.pack(e + "IIIBBH", len(strtab), v, sz, 0x11, 0, 1)
        strtab += n.encode() + b"\0"
    sh.append((".symtab", 2, 0, 0, syms, len(sections) + 2, 16))
    sh.append((".strtab", 3, 0, 0, strtab, 0, 0))
    sh.append((".shstrtab", 3, 0, 0, b"", 0, 0))
    shstrndx = len(sh)   # index counting the null section
    offs = []
    for n, typ, flags, addr, d, link, ent in sh:
        if n == ".shstrtab":
            names_off = {}
            blob = b"\0"
            for m, *_ in sh:
                names_off[m] = len(blob)
                blob += m.encode() + b"\0"
            d = blob
        offs.append((pos, d))
        body += d
        pos += len(d)
    shoff = pos
    table = struct.pack(e + "IIIIIIIIII", *secs[0])
    names_off = {}
    blob = b"\0"
    for m, *_ in sh:
        names_off[m] = len(blob)
        blob += m.encode() + b"\0"
    for (n, typ, flags, addr, d, link, ent), (off, dd) in zip(sh, offs):
        table += struct.pack(e + "IIIIIIIIII", names_off[n], typ, flags, addr, off, len(dd), link, 0, 4, ent)
    ident = b"\x7fELF" + bytes([1, 2 if big else 1, 1]) + bytes(9)
    head = ident + struct.pack(e + "HHIIIIIHHHHHH", 2, 40, 1, 0, 0, shoff, 0, 52, 0, 0, 40, len(sh) + 1, shstrndx)
    return head + body + table


def make_hex(segments, segment_mode=False, per_line=16):
    """Intel HEX text of [(address, bytes)] (extended linear address records, or extended segment records)."""
    lines, upper = [], None
    for a, d in segments:
        for i in range(0, len(d), per_line):
            ad, chunk = a + i, d[i:i + per_line]
            if segment_mode:
                seg = (ad >> 4) & 0xF000
                if seg != upper:
                    lines.append(image.hex_record(2, 0, bytes([seg >> 8, seg & 0xFF])))
                    upper = seg
                lines.append(image.hex_record(0, ad - (seg << 4), chunk))
            else:
                if ad >> 16 != upper:
                    lines.append(image.hex_record(4, 0, bytes([ad >> 24, (ad >> 16) & 0xFF])))
                    upper = ad >> 16
                lines.append(image.hex_record(0, ad & 0xFFFF, chunk))
    lines.append(image.hex_record(1, 0, b""))
    return "\n".join(lines) + "\n"


class Mem:
    """The bytes of the synthetic configuration image: structs written by layout in either byte order."""

    def __init__(self, big=False):
        self.big, self.data, self.syms = big, bytearray(), {}

    def put(self, st, values, align=4):
        while len(self.data) % align:
            self.data.append(0)
        off = len(self.data)
        s = LAYOUT["structs"][st]
        self.data += bytes(s["size"])
        for f, v in values.items():
            d = s["fields"][f]
            self.data[off + d["offset"]:off + d["offset"] + d["size"]] = int(v).to_bytes(d["size"], "big" if self.big else "little")
        return BASE + off

    def raw(self, b, align=4):
        while len(self.data) % align:
            self.data.append(0)
        a = BASE + len(self.data)
        self.data += bytes(b)
        return a

    def poke(self, addr, size, value):
        o = addr - BASE
        self.data[o:o + size] = int(value).to_bytes(size, "big" if self.big else "little")


def synth(modules, big=False, vs=VS, mutate=None):
    """(Mem, symbols) of the configuration image the generator would write for `modules`; mutate(mem, cfg_addr, dev_addrs) pokes."""
    g = cc._Capture("aurix", "", "", vs=vs)
    g.gen_spi(modules["Spi"])
    assert not g.errors, g.errors
    cap = g.cap
    m = Mem(big)
    cfg = m.put("Spi_ConfigType", {})   # 32 bytes at BASE, filled in last
    ch = [m.put("Spi_ChannelConfigType", {"BufferType": int(c["eb"]), "DataWidth": c["width"], "LsbFirst": int(c["lsb"]),
                                          "DefaultData": c["dflt"], "Length": c["len"]}) for c in cap["channels"]]
    chans_addr = ch[0]
    jobs = []
    jc = {}
    for j in cap["jobs"]:
        jc[j["name"]] = m.raw(bytes(j["chans"]), 1)
    for j in cap["jobs"]:
        jobs.append(m.put("Spi_JobConfigType", {"Device": j["dev"], "Channels": jc[j["name"]], "ChannelCount": len(j["chans"])}))
    devs = [m.put("Spi_ExternalDeviceConfigType", {"CsId": d["cs"], "CsEnabled": 1, "CsActiveHigh": 0, "Cpol": d["cpol"], "Cpha": d["cpha"],
                                                    "BaudrateHz": d["hz"], "HwTiming": d["timing"], "HwDelays": d["delays"]}) for d in cap["devices"]]
    m.syms = {"Spi_Config": (cfg, 32)}
    f = LAYOUT["structs"]["Spi_ConfigType"]["fields"]
    for name, v in (("Channels", chans_addr), ("ChannelCount", len(ch)), ("Jobs", jobs[0]), ("JobCount", len(jobs)), ("Devices", devs[0]),
                    ("DeviceCount", len(devs)), ("MisoSelect", cap["miso"]), ("TimeQuantum", 0), ("Module", cap["module"])):
        m.poke(cfg + f[name]["offset"], f[name]["size"], v)
    if mutate:
        mutate(m, cfg, devs)
    return m


def to_image(m, hex_text=None, hex_mutate=None):
    """An image.Image of a Mem: ELF (one section at BASE), HEX of the same bytes (or hex_text)."""
    elf = image.Elf(make_elf([(".rodata", BASE, bytes(m.data))], m.syms, big=m.big))
    text = hex_text if hex_text is not None else make_hex([(BASE, bytes(m.data))])
    return image.Image(elf, image.Hex(text), LAYOUT, "config.elf", "config.hex")


def dev_field(m, devs, i, field):
    d = LAYOUT["structs"]["Spi_ExternalDeviceConfigType"]["fields"][field]
    return devs[i] + d["offset"], d["size"]


def run(mods=None, img=None, snap=None):
    return cc.check({"vs": VS, "arxml": mods, "snapshot": snap, "image": img})


def modules():
    return copy.deepcopy(BASE_MODULES)


def device(mods, name):
    return next(c for c in gen_config.walk(mods["Spi"], "SpiExternalDevice") if c.name == name)


def get(F, label, area, title):
    return [f for f in F if f.device == label and f.area == area and title in f.title]


def errors(F):
    return [f for f in F if f.severity == "error"]


# ----------------------------------------------------------------------------- the readers
class ElfReader(unittest.TestCase):
    def elf(self, big):
        return image.Elf(make_elf([(".rodata", 0x80000000, bytes(range(16))), (".data", 0x80000100, b"\x12\x34\x56\x78")],
                                  {"Spi_Config": (0x80000000, 16), "Other": (0x80000100, 4)}, big=big))

    def test_header_sections_and_symbols_in_both_byte_orders(self):
        for big in (False, True):
            e = self.elf(big)
            self.assertEqual((e.little, e.machine, e.type), (not big, 40, 2))
            self.assertEqual(e.symbols["Spi_Config"], (0x80000000, 16))
            self.assertEqual(e.symbols["Other"], (0x80000100, 4))
            self.assertEqual([s["name"] for s in e.sections][1:3], [".rodata", ".data"])
            self.assertEqual([a for a, _ in e.segments], [0x80000000, 0x80000100])

    def test_data_by_virtual_address_follows_the_byte_order(self):
        le, be = self.elf(False), self.elf(True)
        self.assertEqual(le.read(0x80000004, 4), bytes([4, 5, 6, 7]))
        self.assertEqual(le.uint(0x80000100, 4), 0x78563412)
        self.assertEqual(be.uint(0x80000100, 4), 0x12345678)
        self.assertEqual(be.uint(0x80000100, 2), 0x1234)
        self.assertTrue(le.contains(0x8000000F) and not le.contains(0x80000010) and not le.contains(0x80000008, 16))
        with self.assertRaises(image.ImageError):
            le.read(0x80000010, 1)   # between the sections
        with self.assertRaises(image.ImageError):
            le.read(0x7FFFFFFF, 2)

    def test_bad_files_are_errors_not_tracebacks(self):
        good = make_elf([(".rodata", BASE, b"abcd")], {"x": (BASE, 4)})
        for bad, why in ((b"", "magic"), (b"not an elf at all" * 4, "magic"), (b"\x7fELF\x02\x01\x01" + bytes(60), "ELF32"),
                         (good[:60], "truncated"), (good[:-20], "truncated")):
            with self.assertRaises(image.ImageError, msg=why) as cm:
                image.Elf(bad)
            self.assertIn(why, str(cm.exception))

    def test_program_headers_are_used_without_section_headers(self):
        e = ">"
        data = bytes([1, 2, 3, 4])
        head = b"\x7fELF" + bytes([1, 2, 1]) + bytes(9) + struct.pack(e + "HHIIIIIHHHHHH", 2, 40, 1, 0, 52, 0, 0, 52, 32, 1, 0, 0, 0)
        ph = struct.pack(e + "IIIIIIII", 1, 84, 0x80001000, 0x80001000, 4, 4, 5, 4)
        el = image.Elf(head + ph + data)
        self.assertEqual(el.uint(0x80001000, 4), 0x01020304)


class HexReader(unittest.TestCase):
    def test_data_extended_linear_and_segment_records(self):
        payload = bytes(range(40))
        for seg in (False, True):
            h = image.Hex(make_hex([(0x80010000 if not seg else 0x00012000, payload), (0x80020004 if not seg else 0x00030004, b"\xAA")], segment_mode=seg))
            base = 0x80010000 if not seg else 0x00012000
            self.assertEqual([h.mem[base + i] for i in range(40)], list(payload))
            self.assertEqual(h.mem[0x80020004 if not seg else 0x00030004], 0xAA)
            self.assertEqual(len(h.mem), 41)

    def test_the_record_example_of_the_format(self):
        h = image.Hex(":0300300002337A1E\n:00000001FF\n")   # the example of the Intel HEX specification
        self.assertEqual([h.mem[0x30], h.mem[0x31], h.mem[0x32]], [0x02, 0x33, 0x7A])

    def test_a_bad_checksum_is_a_clear_error(self):
        text = make_hex([(BASE, bytes(range(8)))]).splitlines()
        i = next(k for k, l in enumerate(text) if l[7:9] == "00")
        bad = text[i][:-2] + "%02X" % ((int(text[i][-2:], 16) + 1) & 0xFF)
        with self.assertRaises(image.ImageError) as cm:
            image.Hex("\n".join(text[:i] + [bad] + text[i + 1:]) + "\n")
        self.assertIn("bad checksum", str(cm.exception))
        self.assertIn("line %d" % (i + 1), str(cm.exception))

    def test_malformed_files(self):
        eof = ":00000001FF"
        for text, why in (("", "end-of-file"), (":0300300002337A1E\n", "end-of-file"), ("hello\n" + eof, "not an Intel HEX"),
                          (":0Z\n" + eof, "not"), (eof + "\n:0300300002337A1E\n", "after the end"),
                          (":0400300002337A1E\n" + eof, "length")):
            with self.assertRaises(image.ImageError, msg=text):
                image.Hex(text)

    def test_the_rule_names_the_first_differing_address(self):
        m = synth(modules())
        img = to_image(m)
        self.assertIsNone(img.compare())
        stale = bytearray(m.data)
        stale[0x41] ^= 0x10
        stale[0x90] ^= 0x01
        img = to_image(m, make_hex([(BASE, bytes(stale))]))
        self.assertEqual(img.compare(), (BASE + 0x41, m.data[0x41], stale[0x41], 2))
        short = to_image(m, make_hex([(BASE, bytes(m.data[:-4]))]))   # bytes missing from the HEX
        self.assertEqual(short.compare()[0], BASE + len(m.data) - 4)
        extra = to_image(m, make_hex([(BASE, bytes(m.data)), (BASE + 0x1000, b"\x00")]))   # a byte the ELF does not have
        self.assertEqual(extra.compare(), (BASE + 0x1000, None, 0, 1))


class Decode(unittest.TestCase):
    def test_spi_config_decodes_to_the_arxml_records_in_both_byte_orders(self):
        arx = cc.decode_arxml(modules(), VS)
        for big in (False, True):
            dec = cc.decode_image(to_image(synth(modules(), big)), VS)
            self.assertEqual((dec["module"], dec["miso"]), (0, 0))
            self.assertEqual(len(dec["devices"]), 3)
            for key, a in arx["devices"].items():
                i = dec["devices"][a["idx"]]
                for k in ("cs", "cpol", "cpha", "lsb", "widths", "hz"):
                    self.assertEqual(i[k], a[k], (big, key, k))
                for k in ("lead", "trail", "idle"):
                    self.assertAlmostEqual(i[k], a[k], 6, (key, k))
                self.assertEqual([o for _, o in i["windows"]], [o for _, o in a["windows"]])

    def test_the_time_quantum_scales_the_real_values(self):
        m = synth(modules())
        f = LAYOUT["structs"]["Spi_ConfigType"]["fields"]["TimeQuantum"]
        m.poke(BASE + f["offset"], 1, 1)   # GLOBALCON.TQ = 1: every unit twice as long, SCLK half
        d = image.Image(image.Elf(make_elf([(".rodata", BASE, bytes(m.data))], m.syms)), None, LAYOUT).decode(VS["mcu"]["spiClockHz"])
        arx = cc.decode_arxml(modules(), VS)["devices"]
        self.assertEqual(d["tq"], 1)
        self.assertAlmostEqual(d["devices"][0]["hz"], arx[TCAN_KEY]["hz"] / 2)
        self.assertAlmostEqual(d["devices"][0]["lead"], arx[TCAN_KEY]["lead"] * 2)

    def test_pointers_outside_the_image_and_a_missing_symbol_are_errors(self):
        m = synth(modules())
        f = LAYOUT["structs"]["Spi_ConfigType"]["fields"]["Devices"]
        m.poke(BASE + f["offset"], 4, 0x90000000)
        with self.assertRaises(image.ImageError) as cm:
            to_image(m).decode(100000000)
        self.assertIn("Spi_Config.Devices", str(cm.exception))
        with self.assertRaises(image.ImageError) as cm:
            image.Image(image.Elf(make_elf([(".rodata", BASE, b"\0" * 64)], {})), None, LAYOUT).decode(100000000)
        self.assertIn("Spi_Config", str(cm.exception))


TCAN_KEY = "tcan"


# ----------------------------------------------------------------------------- the checker's image rules
class CheckerImage(unittest.TestCase):
    def test_clean_with_the_arxml_and_with_the_image_alone(self):
        img = to_image(synth(modules()))
        self.assertEqual([f.title for f in errors(run(modules(), img))], [])
        self.assertEqual([f.title for f in errors(run(None, img))], [])
        F = run(modules(), img)
        self.assertEqual([f.rows[0].source for f in get(F, "Board", "Image", "ELF and HEX")], ["image"])
        self.assertIn("config.elf 0x", get(F, TCAN, "Frame", "SPI mode")[0].rows[1].text)

    def test_each_rule_names_the_image_layer(self):
        cases = (("mode", TCAN, "Frame", "SPI mode", "Cpol", 0, 1), ("mode", TCAN, "Frame", "SPI mode", "Cpha", 0, 1),
                 ("cs", PAIR, "Wiring", "chip-select", "CsId", 1, 5), ("sclk", TCAN, "Timing", "SCLK", "BaudrateHz", 0, 0),
                 ("lead", TCAN, "Timing", "lead", "HwDelays", 0, 0), ("trail", TCAN, "Timing", "trail", "HwDelays", 0, 0),
                 ("idle", PAIR, "Timing", "idle", "HwDelays", 1, 0))
        for name, label, area, title, field, idx, val in cases:
            def mutate(m, cfg, devs, field=field, idx=idx, val=val, name=name):
                a, sz = dev_field(m, devs, idx, field)
                if name == "sclk":
                    m.poke(a, sz, 0)
                    m.poke(dev_field(m, devs, idx, "HwTiming")[0], 4, 0)   # Q 0, A+B+C+1 = 1: 100 MHz
                elif name in ("lead", "trail", "idle"):
                    m.poke(a, sz, 0)   # every field 0: one unit of 50 ns
                else:
                    m.poke(a, sz, val)
            img = to_image(synth(modules(), mutate=mutate))
            F = run(modules(), img)
            f = get(F, label, area, title)[0]
            self.assertEqual((f.severity, f.layer), ("error", "image built from another configuration"), name + field)
            self.assertEqual([r.status for r in f.rows][:2], ["ok", "bad"], name + field)
            self.assertIn("config.elf 0x", f.rows[1].text)
            self.assertTrue(cc.render(F).count("image") >= 1)

    def test_the_other_sources_still_pass_when_the_image_alone_is_wrong(self):
        def mutate(m, cfg, devs):
            m.poke(*dev_field(m, devs, 2, "Cpha"), 0)
        F = run(modules(), to_image(synth(modules(), mutate=mutate)))
        self.assertEqual({(f.device, f.title) for f in errors(F)} >= {(CDEV, "SPI mode")}, True)
        self.assertEqual(get(F, TCAN, "Frame", "SPI mode")[0].severity, "ok")

    def test_an_image_built_from_another_configuration(self):
        other = modules()
        device(other, "L9966C").params["SpiBaudrate"] = ["1000000"]
        device(other, "Tcan").params["SpiDataShiftEdge"] = ["LEADING"]
        F = run(modules(), to_image(synth(other)))
        titles = {f.title for f in errors(F)}
        self.assertTrue({"SPI mode", "SCLK agrees across the sources"} <= {t for t in titles} or any("agrees" in t for t in titles), titles)
        f = get(F, CDEV, "Sources", "SCLK")[0]
        self.assertEqual((f.severity, f.layer), ("error", "image built from another configuration"))
        self.assertEqual([r.status for r in f.rows], ["ok", "bad"])
        f = get(F, TCAN, "Sources", "SPI mode")[0]
        self.assertEqual(f.layer, "image built from another configuration")

    def test_job_windows_and_the_board_rows(self):
        other = modules()
        next(c for c in gen_config.walk(other["Spi"], "SpiChannel") if c.name == "TcanWide").params["SpiDataWidth"] = ["16"]
        F = run(modules(), to_image(synth(other)))
        f = get(F, TCAN, "Sources", "job window")[0]
        self.assertEqual((f.severity, f.layer), ("error", "image built from another configuration"))
        # the module and the MISO select of the image against the board
        m = synth(modules())
        fl = LAYOUT["structs"]["Spi_ConfigType"]["fields"]
        m.poke(BASE + fl["Module"]["offset"], 1, 3)
        m.poke(BASE + fl["MisoSelect"]["offset"], 1, 2)
        F = run(modules(), to_image(m))
        for title in ("SPI module", "MISO select"):
            f = get(F, "Board", "Pins", title)[0]
            self.assertEqual((f.severity, f.layer), ("error", "image built from another configuration"), title)

    def test_elf_and_hex_must_match(self):
        m = synth(modules())
        stale = bytearray(m.data)
        at = len(m.data) - 5
        stale[at] ^= 0x01
        F = run(modules(), to_image(m, make_hex([(BASE, bytes(stale))])))
        f = get(F, "Board", "Image", "ELF and HEX")[0]
        self.assertEqual((f.severity, f.layer), ("error", "stale HEX"))
        self.assertIn("config.hex 0x%08X" % (BASE + at), f.rows[0].text)
        self.assertEqual(len(errors(F)), 1)   # only the HEX is stale: the ELF itself still decodes to the configuration
        self.assertIn("stale HEX", cc.render(F))
        # a HEX that misses bytes or holds extra ones fails too
        F = run(modules(), to_image(m, make_hex([(BASE, bytes(m.data[:-1]))])))
        self.assertEqual(get(F, "Board", "Image", "ELF and HEX")[0].layer, "stale HEX")
        F = run(modules(), to_image(m, make_hex([(BASE, bytes(m.data)), (BASE + 0x2000, b"\x01")])))
        self.assertEqual(get(F, "Board", "Image", "ELF and HEX")[0].layer, "stale HEX")

    def test_no_hex_means_no_rule_and_a_broken_image_is_a_finding(self):
        m = synth(modules())
        img = to_image(m)
        img.hex = None
        F = run(modules(), img)
        self.assertEqual(get(F, "Board", "Image", "ELF and HEX"), [])
        self.assertEqual(errors(F), [])
        fl = LAYOUT["structs"]["Spi_ConfigType"]["fields"]["Jobs"]
        m.poke(BASE + fl["offset"], 4, 0x12345678)
        F = run(modules(), to_image(m))
        f = get(F, "Board", "Sources", "image cannot be read")[0]
        self.assertEqual((f.severity, f.layer), ("error", "the image file"))
        self.assertIn("Spi_Config.Jobs", f.rows[0].text)

    def test_devices_missing_from_the_image(self):
        m = synth(modules())
        fl = LAYOUT["structs"]["Spi_ConfigType"]["fields"]["DeviceCount"]
        m.poke(BASE + fl["offset"], 1, 2)   # the third device is cut off (its jobs now name a device beyond the table)
        with self.assertRaises(image.ImageError):
            to_image(m).decode(100000000)
        F = run(modules(), to_image(m))
        self.assertTrue(any(f.layer == "the image file" for f in errors(F)))


class DamagedSources(unittest.TestCase):
    """A source that exists but cannot be read is an error finding naming the file and the reason (exit 1); only an absent one is a note."""

    def files(self, d, hex_text=None, elf_bytes=None):
        m = synth(modules())
        elf, hx = os.path.join(d, "config.elf"), os.path.join(d, "config.hex")
        with open(elf, "wb") as f:
            f.write(elf_bytes if elf_bytes is not None else make_elf([(".rodata", BASE, bytes(m.data))], m.syms))
        if hex_text is not False:
            with open(hx, "w", newline="\n") as f:
                f.write(hex_text if hex_text is not None else make_hex([(BASE, bytes(m.data))]))
        return elf, hx

    def run_main(self, *args):
        import contextlib
        import io
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = cc.main(["--arxml", ARXML, "--snapshot", os.path.join(os.path.dirname(ARXML), "none.json")] + list(args))
        return code, out.getvalue()

    def hex_case(self, text, expect):
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            elf, hx = self.files(d, text)
            code, out = self.run_main("--image", elf)
            self.assertEqual(code, 1, out)
            self.assertIn("ERROR Board  Image  ELF and HEX contents identical", out)
            self.assertIn("MISMATCH: stale HEX", out)
            self.assertIn(expect, out)
            self.assertNotIn("NOTE image skipped", out)
            self.assertNotIn("HEX skipped", out)

    def test_a_bad_checksum_in_the_hex(self):
        lines = make_hex([(BASE, bytes(range(40)))]).splitlines()
        i = next(k for k, l in enumerate(lines) if l[7:9] == "00")
        lines[i] = lines[i][:-2] + "%02X" % ((int(lines[i][-2:], 16) + 1) & 0xFF)
        self.hex_case("\n".join(lines) + "\n", "bad checksum")

    def test_a_truncated_hex(self):
        text = make_hex([(BASE, bytes(range(64)))])
        self.hex_case(text[:len(text) // 2 - 5], "config.hex")
        self.hex_case(text.rsplit(":00000001FF", 1)[0], "end-of-file")

    def test_the_elf_is_still_checked_when_the_hex_is_damaged(self):
        import tempfile
        other = modules()
        device(other, "L9966C").params["SpiBaudrate"] = ["1000000"]
        m = synth(other)
        with tempfile.TemporaryDirectory() as d:
            elf, hx = self.files(d, "garbage\n", make_elf([(".rodata", BASE, bytes(m.data))], m.syms))
            code, out = self.run_main("--image", elf)
            self.assertIn("stale HEX", out)
            self.assertIn("image built from another configuration", out)

    def test_a_missing_explicit_hex(self):
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            elf, hx = self.files(d)
            code, out = self.run_main("--image", elf, "--hex", os.path.join(d, "nothere.hex"))
            self.assertEqual(code, 1, out)
            self.assertIn("stale HEX", out)
            self.assertIn("nothere.hex", out)
            self.assertNotIn("NOTE image skipped", out)

    def test_a_corrupt_elf(self):
        import tempfile
        for bad in (b"this is not an ELF file at all", make_elf([(".rodata", BASE, b"abcd" * 8)], {})[:70]):
            with tempfile.TemporaryDirectory() as d:
                elf, hx = self.files(d, elf_bytes=bad)
                code, out = self.run_main("--image", elf)
                self.assertEqual(code, 1, out)
                self.assertIn("ERROR Board  Sources  image cannot be read", out)
                self.assertIn("config.elf", out)
                self.assertNotIn("NOTE image skipped", out)

    def test_absent_sources_are_notes(self):
        code, out = self.run_main("--image", os.path.join(os.path.dirname(ARXML), "none.elf"))
        self.assertEqual(code, 0, out)
        self.assertIn("NOTE image skipped", out)
        self.assertIn("(partial: snapshot, image skipped)", out)


class Report(unittest.TestCase):
    def test_image_rows_name_the_table_entry_and_cite_both_mode_fields(self):
        F = run(modules(), to_image(synth(modules())))
        # mode rows are only listed on errors: look at the rows of the finding itself
        f = get(F, PAIR, "Frame", "SPI mode")[0]
        t = f.rows[1].text
        self.assertRegex(t, r"^config\.elf 0x[0-9A-F]{8}: Spi_Devices\[1\]\.Cpol = 0, 0x[0-9A-F]{8}: Cpha = 1$")
        self.assertIn("Spi_Devices[2].CsId", get(F, CDEV, "Wiring", "chip-select")[0].rows[1].text)

    def test_byte_count_is_singular_or_plural(self):
        m = synth(modules())
        one = bytearray(m.data)
        one[-3] ^= 1
        two = bytearray(m.data)
        two[-3] ^= 1
        two[-4] ^= 1
        self.assertIn("(1 byte differs)", cc.render(run(modules(), to_image(m, make_hex([(BASE, bytes(one))])))))
        self.assertIn("(2 bytes differ)", cc.render(run(modules(), to_image(m, make_hex([(BASE, bytes(two))])))))

    def test_the_status_column_lines_up(self):
        def mutate(m, cfg, devs):
            m.poke(*dev_field(m, devs, 2, "Cpha"), 0)
        F = [f for f in run(modules(), to_image(synth(modules(), mutate=mutate))) if f.severity == "error"]
        self.assertTrue(F)
        for f in F:
            w = max([62] + [len(r.text) for r in f.rows])
            for line, r in zip(cc.render([f]).splitlines()[1:], f.rows):
                self.assertEqual(line[15 + w], " ", line)
                self.assertEqual(line[16 + w:].split(":")[0], {"ok": "ok", "bad": "MISMATCH"}[r.status], line)
        self.assertTrue(any(len(r.text) > 62 for f in F for r in f.rows), "an image row is wider than the old column")


class CommandLine(unittest.TestCase):
    def test_image_and_hex_options(self):
        import argparse
        import tempfile
        m = synth(modules())
        with tempfile.TemporaryDirectory() as d:
            elf, hx, other = os.path.join(d, "config.elf"), os.path.join(d, "config.hex"), os.path.join(d, "other.hex")
            with open(elf, "wb") as f:
                f.write(make_elf([(".rodata", BASE, bytes(m.data))], m.syms))
            with open(hx, "w") as f:
                f.write(make_hex([(BASE, bytes(m.data))]))
            with open(other, "w") as f:
                f.write(make_hex([(BASE, bytes(m.data[:-4]))]))
            ns = dict(variant=None, test_mcu=None, arxml=ARXML, snapshot=os.path.join(d, "none.json"))
            src, notes, skipped = cc.load_sources(argparse.Namespace(image=elf, hex=None, **ns))
            self.assertEqual((src["image"].hex_path, skipped), (hx, ["snapshot"]))
            self.assertTrue(any("next to it" in n for n in notes))
            src, notes, skipped = cc.load_sources(argparse.Namespace(image=elf, hex=other, **ns))
            self.assertEqual(src["image"].hex_path, other)
            self.assertTrue(any("--hex" in n for n in notes))
            os.remove(hx)
            src, notes, skipped = cc.load_sources(argparse.Namespace(image=elf, hex=None, **ns))
            self.assertEqual((src["image"].hex, "HEX" in skipped), (None, True))
            src, notes, skipped = cc.load_sources(argparse.Namespace(image=os.path.join(d, "missing.elf"), hex=None, **ns))
            self.assertEqual((src["image"], "image" in skipped), (None, True))
            self.assertTrue(any(n.startswith("NOTE image skipped") for n in notes))


if __name__ == "__main__":
    unittest.main()
