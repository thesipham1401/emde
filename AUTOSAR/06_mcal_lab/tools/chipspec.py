#!/usr/bin/env python3
"""chipspec.py - the SPI facts of each chip on the SPI wire, each with its data-sheet citation.

One table, read by the Requirements page (tools/datasheet.py) and by the configuration checker. A test
(tests/test_chipspec.py) ties every figure to the constant in the C chip model (vmcu/dev_tcan2451.c, dev_l9966.c).
Every figure and page was checked against the PDFs in D:/Embedded/datasheet/SBC (page = the printed page number,
which is also the PDF page).

    CHIPS["tcan"]   TCAN2451-Q1 (SLLSFO8C), as the board brings it up: mode 0, one-byte mode
    CHIPS["l9966"]  L9966 (DS12459 Rev 10); the pair A/B and C are the same part

Each fact is a value plus a cite string; a fact's value is read as spec["cpol"], its source as spec["cite"]["cpol"].
Keys: cpol, cpha, lsb_first, sclk_max_hz, lead_min_ns (CS fall to first SCLK edge), trail_min_ns (last SCLK edge to
CS rise), idle_min_ns (CS high between two frames), field_bits and window_bits (see below).

Frame width. The QSPI sends SpiDataWidth bits per channel and a job clocks all its channels inside one CS-low
window. What each chip accepts:
  field_bits    the chip's protocol is built of fields of this many bits, so SpiDataWidth must be a multiple of it
                (TCAN2451: 8-bit address/data/CRC bytes; L9966: 16-bit instruction and data words)
  window_bits   the total bits of one CS-low window: a tuple of the allowed sizes, or None with window_min_bits and
                window_step_bits (the L9966: 32, or a burst of 16 * n bits, n >= 2)
Standard library only.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import CS_ROLES  # noqa: E402

TCAN_DS = "TCAN2451-Q1 data sheet (SLLSFO8C)"
L9966_DS = "L9966 data sheet (DS12459 Rev 10)"

CHIPS = {
    "tcan": {
        "name": "TCAN2451",
        "doc": TCAN_DS,
        "cpol": 0, "cpha": 0,                       # mode 0 after reset
        "lsb_first": False,
        "sclk_max_hz": 4000000,                     # one-byte mode (BYTE_CNT = 0): what the board brings up
        "sclk_max_two_byte_hz": 2000000,            # two-byte mode (BYTE_CNT = 1)
        "lead_min_ns": 100,                         # tnCSS
        "trail_min_ns": 100,                        # tnCSH
        "idle_min_ns": 50,                          # tnCSD
        "field_bits": 8,
        "window_bits": (16, 24),                    # 16: address + data; 24: two data bytes or data + CRC byte
        "window_min_bits": None, "window_step_bits": None,
        "cite": {
            "cpol": "%s §8.3.9.3 Table 8-7, page 49; §9.1.3 Table 9-5, page 118" % TCAN_DS,
            "cpha": "%s §8.3.9.3 Table 8-7, page 49; §9.1.3 Table 9-5, page 118" % TCAN_DS,
            "lsb_first": "%s §8.3.9, page 46; Figures 8-8 to 8-11, pages 47 and 48 (address bits [6:0] then R/W, then data [7:0], in time order)" % TCAN_DS,
            "sclk_max_hz": "%s §6.9 Switching Characteristics, page 24" % TCAN_DS,
            "sclk_max_two_byte_hz": "%s §6.9 Switching Characteristics, page 24" % TCAN_DS,
            "lead_min_ns": "%s §6.9 Switching Characteristics (continued), page 25" % TCAN_DS,
            "trail_min_ns": "%s §6.9 Switching Characteristics (continued), page 25" % TCAN_DS,
            "idle_min_ns": "%s §6.9 Switching Characteristics (continued), page 25" % TCAN_DS,
            "field_bits": "%s §8.3.9, page 46; §8.3.9.1, page 48" % TCAN_DS,
            "window_bits": "%s §8.3.9, page 46 (one byte: 16 bits; two bytes: 24); §8.3.9.1, page 48 (CRC: a third byte)" % TCAN_DS,
        },
    },
    "l9966": {
        "name": "L9966",
        "doc": L9966_DS,
        "cpol": 0, "cpha": 1,
        "lsb_first": False,
        "sclk_max_hz": 10000000,                    # fSPICLK
        "sclk_max_two_byte_hz": None,
        "lead_min_ns": 180,                         # tlead
        "trail_min_ns": 45,                         # tlag
        "idle_min_ns": 400,                         # tSPICS-high
        "field_bits": 16,
        "window_bits": None,
        "window_min_bits": 32,                      # one frame: 16-bit instruction + 16-bit data
        "window_step_bits": 16,                     # a burst adds 16-bit data words
        "cite": {
            "cpol": "%s §13.3, page 53; §13.1 item 3, page 51" % L9966_DS,
            "cpha": "%s §13.3, page 53; §13.1 item 3, page 51" % L9966_DS,
            "lsb_first": "%s §13.4 Table 34, page 53 (bit 31 first on MOSI)" % L9966_DS,
            # Table 39 lists 10 MHz in its Typ column and §13.1 (p51) says "designed to work up to 10 MHz": the lab uses it as the maximum
            "sclk_max_hz": "%s §13.1, page 51; §13.6 Table 39, page 58" % L9966_DS,
            "sclk_max_two_byte_hz": None,
            "lead_min_ns": "%s §13.6 Table 39, page 58" % L9966_DS,
            "trail_min_ns": "%s §13.6 Table 39, page 58" % L9966_DS,
            "idle_min_ns": "%s §13.6 Table 39, page 58; §13.1 item 8, page 51" % L9966_DS,
            "field_bits": "%s §13.4 Tables 34 to 36, pages 53 and 54" % L9966_DS,
            "window_bits": "%s §13.1, page 51 (32 bits, or 16 * (m + 1) in burst mode); §13.5, pages 55 and 56" % L9966_DS,
        },
    },
}

# the chips on the SPI wire of the board (datasheet.spi_chips keys) -> chipspec key, the board.csLines role of the
# chip-select output, and the SpiExternalDevice container the reference configuration gives it
SPEC_OF_CHIP = {"tcan": "tcan", "l9966ab": "l9966", "l9966c": "l9966"}
ROLE_OF_CHIP = {"tcan": "tcan", "l9966ab": "l9966Pair", "l9966c": "l9966C"}
DEVICE_OF_CHIP = {"tcan": "Tcan", "l9966ab": "L9966Pair", "l9966c": "L9966C"}


def chips_of(vs):
    """[(chip key, spec, CS line number)] of the chips on the SPI wire of the variant set vs, top to bottom:
    chip key is the key datasheet.spi_chips uses ('tcan', 'l9966ab', 'l9966c'), spec the CHIPS entry, the CS line
    the SLSOn number the board wires to the chip (vs['mcu']['board']['csLines'])."""
    lines = vs["mcu"]["board"]["csLines"]
    assert set(ROLE_OF_CHIP.values()) == {role for role, _ in CS_ROLES}
    return [(k, CHIPS[SPEC_OF_CHIP[k]], lines[ROLE_OF_CHIP[k]]) for k in ("tcan", "l9966ab", "l9966c")]


def window_ok(spec, bits):
    """True when bits is a size the chip accepts in one CS-low window. A static check cannot see the chip's own settings:
    the TCAN2451 takes 16 bits with BYTE_CNT = 0 and CRC off, 24 with BYTE_CNT = 1 or CRC on; an L9966 with CLK_MON = 1
    takes only 32 bits or 16 + an odd multiple of 16."""
    if spec["window_bits"] is not None:
        return bits in spec["window_bits"]
    return bits >= spec["window_min_bits"] and bits % spec["window_step_bits"] == 0


def window_text(spec):
    """The allowed window sizes as text: '16 or 24 bits'."""
    if spec["window_bits"] is not None:
        return " or ".join(str(b) for b in spec["window_bits"]) + " bits"
    return "%d bits, or more in steps of %d (burst)" % (spec["window_min_bits"], spec["window_step_bits"])
