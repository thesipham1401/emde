#!/usr/bin/env python3
"""image.py - the configuration image (R5-2): readers for what `build.py image` writes, and the decoder the checker uses.

    ELF32 reader   header, section headers, the symbol table (.symtab/.strtab) and the data by virtual address; both byte orders
                   (the lab builds little-endian only).
    Intel HEX      record types 00 (data), 01 (end), 02 (extended segment address), 03/05 (start address, ignored) and 04 (extended
                   linear address); every checksum is verified, a bad one raises ImageError.
    Reader         reads a struct of config_layout.json at an address, follows pointers; resolve(symbol) gives a symbol's address.
    decode_spi     Spi_Config -> the per-device records the checker compares: CsId, Cpol, Cpha, real SCLK (the MCU page formula
                   f(QSPI) / ((TQ + 1)(Q + 1)(A + B + C + 1)) with TQ = Spi_Config.TimeQuantum), real CS lead/trail/idle in ns,
                   channels and jobs (window sizes), MisoSelect and Module.
    Image          the ELF, its HEX and the layout together, with the ELF = HEX rule (compare()).

Standard library only. Python: python tools/image.py config.elf [config.hex] prints the decoded image.
"""
import json
import os
import struct
import sys

PT_LOAD, SHT_PROGBITS, SHT_SYMTAB, SHT_NOBITS, SHF_ALLOC = 1, 1, 2, 8, 2


class ImageError(Exception):
    """A file that is not what it should be (a bad ELF, a bad HEX line, a pointer outside the image)."""


# ----------------------------------------------------------------------------- ELF32
class Elf:
    """An ELF32 file. .segments: [(address, bytes)] of the loadable data (SHF_ALLOC sections that hold bytes, else PT_LOAD
    segments); .symbols: {name: (value, size)}."""

    def __init__(self, data, name="config.elf"):
        self.name = name
        if len(data) < 52 or data[:4] != b"\x7fELF":
            raise ImageError("%s is not an ELF file (no ELF magic)" % name)
        if data[4] != 1:
            raise ImageError("%s is not ELF32 (class %d)" % (name, data[4]))
        if data[5] not in (1, 2):
            raise ImageError("%s: unknown byte order %d" % (name, data[5]))
        self.little = data[5] == 1
        e = "<" if self.little else ">"
        self.e = e
        self.data = data
        try:
            (self.type, self.machine, _, self.entry, self.phoff, self.shoff, _, _, self.phentsize, self.phnum,
             self.shentsize, self.shnum, self.shstrndx) = struct.unpack_from(e + "HHIIIIIHHHHHH", data, 16)
            self.sections = self._sections()
            self.symbols = self._symbols()
            self.segments = self._loadable()
        except (struct.error, IndexError, ValueError) as ex:
            raise ImageError("%s is truncated or corrupt (%s)" % (name, ex))

    def _sections(self):
        out = []
        for i in range(self.shnum if self.shoff else 0):
            n, typ, flags, addr, off, size, link, info, align, ent = struct.unpack_from(self.e + "IIIIIIIIII", self.data, self.shoff + i * self.shentsize)
            out.append({"name_off": n, "type": typ, "flags": flags, "addr": addr, "off": off, "size": size, "link": link, "entsize": ent})
        if out and self.shstrndx < len(out):
            st = out[self.shstrndx]
            for s in out:
                s["name"] = self._cstr(st["off"] + s["name_off"])
        return out

    def _cstr(self, pos):
        end = self.data.index(b"\0", pos)
        return self.data[pos:end].decode("latin-1")

    def _symbols(self):
        out = {}
        for s in self.sections:
            if s["type"] != SHT_SYMTAB:
                continue
            stroff = self.sections[s["link"]]["off"]
            for i in range(s["size"] // 16):
                n, value, size, info, other, shndx = struct.unpack_from(self.e + "IIIBBH", self.data, s["off"] + i * 16)
                if n:
                    out[self._cstr(stroff + n)] = (value, size)
        return out

    def _loadable(self):
        segs = [(s["addr"], bytes(self.data[s["off"]:s["off"] + s["size"]])) for s in self.sections
                if s["flags"] & SHF_ALLOC and s["type"] != SHT_NOBITS and s["size"]]
        if not segs:   # no section headers: the program headers
            for i in range(self.phnum if self.phoff else 0):
                typ, off, vaddr, paddr, filesz, memsz, flags, align = struct.unpack_from(self.e + "IIIIIIII", self.data, self.phoff + i * self.phentsize)
                if typ == PT_LOAD and filesz:
                    segs.append((vaddr, bytes(self.data[off:off + filesz])))
        return sorted(segs)

    def bytes_at(self):
        """{address: byte value} of all the loadable data."""
        m = {}
        for a, b in self.segments:
            for i, v in enumerate(b):
                m[a + i] = v
        return m

    def read(self, addr, n):
        """n bytes at virtual address addr; ImageError if any of them is outside the loadable data."""
        for a, b in self.segments:
            if a <= addr and addr + n <= a + len(b):
                return b[addr - a:addr - a + n]
        raise ImageError("0x%08X..0x%08X is outside the data of %s" % (addr, addr + n - 1, self.name))

    def contains(self, addr, n=1):
        return any(a <= addr and addr + n <= a + len(b) for a, b in self.segments)

    def uint(self, addr, size):
        return int.from_bytes(self.read(addr, size), "little" if self.little else "big")


def load_elf(path):
    with open(path, "rb") as f:
        return Elf(f.read(), os.path.basename(path))


# ----------------------------------------------------------------------------- Intel HEX
class Hex:
    """An Intel HEX file: .mem is {address: byte}."""

    def __init__(self, text, name="config.hex"):
        self.name = name
        self.mem = {}
        base = 0
        ended = False
        for n, raw in enumerate(text.splitlines(), 1):
            line = raw.strip()
            if not line:
                continue
            where = "%s line %d" % (name, n)
            if ended:
                raise ImageError("%s: data after the end-of-file record" % where)
            if line[0] != ":" or len(line) < 11 or len(line) % 2 == 0:
                raise ImageError("%s: not an Intel HEX record" % where)
            try:
                rec = bytes.fromhex(line[1:])
            except ValueError:
                raise ImageError("%s: not hexadecimal" % where)
            if len(rec) != rec[0] + 5:
                raise ImageError("%s: the length byte %d does not match the record" % (where, rec[0]))
            if sum(rec) & 0xFF:
                raise ImageError("%s: bad checksum (record has 0x%02X, should be 0x%02X)" % (where, rec[-1], (-sum(rec[:-1])) & 0xFF))
            ln, addr, typ, body = rec[0], (rec[1] << 8) | rec[2], rec[3], rec[4:4 + rec[0]]
            if typ == 0:
                for i, v in enumerate(body):
                    self.mem[(base + addr + i) & 0xFFFFFFFF] = v
            elif typ == 1:
                ended = True
            elif typ == 2 and ln == 2:
                base = ((body[0] << 8) | body[1]) << 4
            elif typ == 4 and ln == 2:
                base = ((body[0] << 8) | body[1]) << 16
            elif typ in (3, 5) and ln == 4:
                pass
            else:
                raise ImageError("%s: unsupported or malformed record type %02X" % (where, typ))
        if not ended:
            raise ImageError("%s: no end-of-file record" % name)


def load_hex(path):
    with open(path, encoding="ascii", errors="replace") as f:
        return Hex(f.read(), os.path.basename(path))


def hex_record(typ, addr, body):
    """One Intel HEX line (used by the tests to build and to repair files)."""
    rec = bytes([len(body), addr >> 8 & 0xFF, addr & 0xFF, typ]) + bytes(body)
    return ":" + (rec + bytes([(-sum(rec)) & 0xFF])).hex().upper()


# ----------------------------------------------------------------------------- structs by layout
class Reader:
    """Reads the structs of config_layout.json out of an ELF."""

    def __init__(self, elf, layout):
        self.elf, self.layout = elf, layout

    def resolve(self, symbol):
        """The address of a symbol of the ELF."""
        if symbol not in self.elf.symbols:
            raise ImageError("symbol %s is not in %s" % (symbol, self.elf.name))
        return self.elf.symbols[symbol][0]

    def struct(self, name, addr):
        """{field: int} of the struct `name` at addr (pointers are plain addresses)."""
        try:
            st = self.layout["structs"][name]
        except KeyError:
            raise ImageError("the layout has no struct %s" % name)
        self.elf.read(addr, st["size"])
        out = {"@": addr}
        for f, d in st["fields"].items():
            out[f] = self.elf.uint(addr + d["offset"], d["size"])
        return out

    def field_addr(self, name, addr, field):
        return addr + self.layout["structs"][name]["fields"][field]["offset"]

    def fields(self, name, addr):
        """{field: address} of the fields of the struct `name` at addr."""
        return {f: addr + d["offset"] for f, d in self.layout["structs"][name]["fields"].items()}

    def array(self, elem, ptr, count, what):
        """The `count` elements of the array at ptr: [struct dict] for a struct, [int] for a scalar; a pointer outside the image
        is an error naming `what`."""
        if elem not in self.layout.get("elements", {}):
            raise ImageError("the layout has no array element %s" % elem)
        size, t = self.layout["elements"][elem]["size"], self.layout["elements"][elem]["type"]
        if count == 0:
            return []
        if not self.elf.contains(ptr, count * size):
            raise ImageError("%s = 0x%08X: %d elements of %d bytes are not inside the image" % (what, ptr, count, size))
        if t in self.layout["structs"]:
            return [self.struct(t, ptr + i * size) for i in range(count)]
        return [self.elf.uint(ptr + i * size, size) for i in range(count)]


def decode_spi(reader, fqspi_hz):
    """Spi_Config of the image as the checker's per-device records.

    Returns {"module", "miso", "tq", "addr" (of Spi_Config), "faddr" ({field: address}), "devices": [...], "channels": [...], "jobs": [...]}. A device holds: idx,
    addr, cs, cpol, cpha, baud, timing, delays, hz, lead, trail, idle (ns) and "jobs": the jobs on it, each {"idx", "chans":
    [{"id", "width", "eb", "len", "lsb"}]}. fqspi_hz is the module clock (the variant set's: an image does not hold it)."""
    caddr = reader.resolve("Spi_Config")
    cfg = reader.struct("Spi_ConfigType", caddr)
    chans = reader.array("Channels", cfg["Channels"], cfg["ChannelCount"], "Spi_Config.Channels")
    jobs = reader.array("Jobs", cfg["Jobs"], cfg["JobCount"], "Spi_Config.Jobs")
    devs = reader.array("Devices", cfg["Devices"], cfg["DeviceCount"], "Spi_Config.Devices")
    channels = [{"id": i, "width": c["DataWidth"], "eb": c["BufferType"] == 1, "len": c["Length"], "lsb": bool(c["LsbFirst"]), "addr": c["@"],
                 "faddr": reader.fields("Spi_ChannelConfigType", c["@"])} for i, c in enumerate(chans)]
    jl = []
    for i, j in enumerate(jobs):
        ids = reader.array("JobChannels", j["Channels"], j["ChannelCount"], "Spi_Jobs[%d].Channels" % i)
        for k in ids:
            if k >= len(channels):
                raise ImageError("job %d lists channel %d, but the image has %d channels" % (i, k, len(channels)))
        jl.append({"idx": i, "dev": j["Device"], "chans": [channels[k] for k in ids], "addr": j["@"]})
    tq = cfg["TimeQuantum"]
    out = []
    for i, d in enumerate(devs):
        q, a, b, c = d["HwTiming"] & 0x3F, (d["HwTiming"] >> 6) & 3, (d["HwTiming"] >> 8) & 3, (d["HwTiming"] >> 10) & 3
        unit = (tq + 1) * (q + 1) * 1e9 / fqspi_hz
        dl = d["HwDelays"]
        out.append({"idx": i, "addr": d["@"], "cs": d["CsId"], "cpol": d["Cpol"], "cpha": d["Cpha"], "baud": d["BaudrateHz"],
                    "timing": d["HwTiming"], "delays": dl, "faddr": reader.fields("Spi_ExternalDeviceConfigType", d["@"]), "hz": fqspi_hz / ((tq + 1) * (q + 1) * (a + b + c + 1)),
                    "lead": (((dl >> 10) & 7) + 1) * unit, "trail": (((dl >> 16) & 7) + 1) * unit, "idle": (((dl >> 4) & 7) + 1) * unit,
                    "jobs": [j for j in jl if j["dev"] == i]})
    for j in jl:
        if j["dev"] >= len(out):
            raise ImageError("job %d uses device %d, but the image has %d devices" % (j["idx"], j["dev"], len(out)))
    return {"module": cfg["Module"], "miso": cfg["MisoSelect"], "tq": tq, "addr": caddr, "faddr": reader.fields("Spi_ConfigType", caddr), "devices": out, "channels": channels, "jobs": jl}


# ----------------------------------------------------------------------------- the image as a whole
class Image:
    """config.elf, config.hex (or None) and the layout; decoded lazily by the checker."""

    def __init__(self, elf, hexf, layout, elf_path="config.elf", hex_path=None, hex_error=None):
        self.elf, self.hex, self.layout = elf, hexf, layout
        self.elf_path, self.hex_path = elf_path, hex_path
        self.hex_error = hex_error   # why a HEX that was given or found could not be read (None: read, or none exists)

    @classmethod
    def load(cls, elf_path, hex_path=None, layout_path=None):
        """Loads the files; the HEX is `hex_path`, else config.hex next to the ELF if it exists (None: no HEX); the layout is
        config_layout.json next to the ELF, else the generator's own. The ELF and the layout are needed: ImageError / OSError if they
        cannot be read. A HEX that exists (or was named) but cannot be read does not raise: .hex is None and .hex_error says why."""
        elf = load_elf(elf_path)
        folder = os.path.dirname(os.path.abspath(elf_path))
        hexf, hex_error = None, None
        if hex_path is None:
            cand = os.path.join(folder, os.path.splitext(os.path.basename(elf_path))[0] + ".hex")
            hex_path = cand if os.path.exists(cand) else None
        if hex_path is not None:
            try:
                hexf = load_hex(hex_path)
            except (ImageError, OSError) as e:
                hex_error = str(e) if isinstance(e, ImageError) else "cannot read %s (%s)" % (hex_path, e.strerror or e)
        layout_path = layout_path or os.path.join(folder, "config_layout.json")
        if os.path.exists(layout_path):
            try:
                with open(layout_path, encoding="utf-8") as f:
                    layout = json.load(f)
            except ValueError as e:
                raise ImageError("%s is not valid JSON (%s)" % (layout_path, e))
        else:
            import gen_config
            layout = gen_config.config_layout()
        return cls(elf, hexf, layout, elf_path, hex_path, hex_error)

    def decode(self, fqspi_hz):
        return decode_spi(Reader(self.elf, self.layout), fqspi_hz)

    def compare(self):
        """The ELF = HEX rule (addresses are the sections' load addresses sh_addr; llvm-objcopy writes the HEX at the LMA, which is
        the same here: the linker script puts every section `> FLASH` and nothing is copied to RAM, so VMA = LMA): every byte of the ELF's loadable data equals the HEX at the same address and the HEX has no byte
        outside it. Returns None if it holds, else (address, elf byte or None, hex byte or None, count of differing bytes) of the
        lowest differing address."""
        e, h = self.elf.bytes_at(), self.hex.mem
        diff = sorted(a for a in set(e) | set(h) if e.get(a) != h.get(a))
        if not diff:
            return None
        return diff[0], e.get(diff[0]), h.get(diff[0]), len(diff)


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    clock = None
    if "--clock-hz" in argv:   # the image does not hold the module clock: without it only the raw fields are printed
        i = argv.index("--clock-hz")
        try:
            clock = int(argv[i + 1])
        except (IndexError, ValueError):
            sys.exit("ERROR --clock-hz needs a number (the QSPI module clock in Hz)")
        argv = argv[:i] + argv[i + 2:]
    if not argv:
        sys.exit("usage: python tools/image.py config.elf [config.hex] [--clock-hz N]")
    try:
        img = Image.load(argv[0], argv[1] if len(argv) > 1 else None)
        if img.hex_error:
            print("ERROR %s" % img.hex_error)
        print("%s: %d loadable bytes at %s, %d symbols" % (img.elf.name, sum(len(b) for _, b in img.elf.segments),
              ", ".join("0x%08X" % a for a, _ in img.elf.segments), len(img.elf.symbols)))
        if img.hex is not None:
            c = img.compare()
            print("%s: %d bytes; ELF = HEX: %s" % (img.hex.name, len(img.hex.mem), "yes" if c is None else "NO, first difference at 0x%08X" % c[0]))
        d = img.decode(clock or 1)
        derived = () if clock else ("hz", "lead", "trail", "idle")   # real SCLK and CS times need the clock
        d["devices"] = [{k: v for k, v in dev.items() if k not in derived + ("jobs", "faddr")} for dev in d["devices"]]
        print(json.dumps({k: v for k, v in d.items() if k not in ("channels", "jobs", "faddr")}, indent=1, default=str))
    except (ImageError, OSError) as e:
        sys.exit("ERROR %s" % e)


if __name__ == "__main__":
    main()
