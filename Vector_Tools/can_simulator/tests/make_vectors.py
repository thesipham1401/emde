"""Generate reference encode/decode vectors for the JS signal codec with cantools.

Run from Vector_Tools/can_simulator:   python tests/make_vectors.py
Writes tests/vectors.json. Re-run only when the BodyNet reference DBC changes.
"""
import json
import random
from pathlib import Path

import cantools

HERE = Path(__file__).resolve().parent
DBC = HERE.parents[1] / "week01_can_and_dbc" / "reference" / "BodyNet_reference.dbc"
OUT = HERE / "vectors.json"


def raw_range(sig):
    if sig.is_signed:
        return -(1 << (sig.length - 1)), (1 << (sig.length - 1)) - 1
    return 0, (1 << sig.length) - 1


def mux_pages(msg):
    pages = sorted({p for s in msg.signals if s.multiplexer_ids for p in s.multiplexer_ids})
    return pages or [None]


def active(msg, page):
    return [s for s in msg.signals if s.is_multiplexer or not s.multiplexer_ids or page in s.multiplexer_ids]


def decoded(msg, data):
    raw = msg.decode(data, decode_choices=False, scaling=False)
    phys = msg.decode(data, decode_choices=False, scaling=True)
    return {k: {"raw": raw[k], "phys": phys[k]} for k in raw}


def main():
    db = cantools.database.load_file(str(DBC))
    rng = random.Random(1234)
    encode_vectors, decode_vectors = [], []
    for msg in db.messages:
        for page in mux_pages(msg):
            sigs = active(msg, page)
            for case in ("min", "max", "zero", "mid1", "mid2"):
                raws = {}
                for s in sigs:
                    lo, hi = raw_range(s)
                    if s.is_multiplexer:
                        raws[s.name] = page
                    elif case == "min":
                        raws[s.name] = lo
                    elif case == "max":
                        raws[s.name] = hi
                    elif case == "zero":
                        raws[s.name] = 0
                    else:
                        raws[s.name] = rng.randint(lo, hi)
                # bytes come from the exact raw values; the JS side must reach them from physical values
                data = msg.encode(raws, scaling=False, strict=False)
                phys = {s.name: raws[s.name] * s.scale + s.offset for s in sigs}
                encode_vectors.append({"message": msg.name, "mux": page, "phys": phys,
                                       "bytes": list(data), "decoded": decoded(msg, data)})
        for _ in range(10):
            while True:
                data = bytes(rng.randrange(256) for _ in range(msg.length))
                try:
                    dec = decoded(msg, data)
                    break
                except Exception:  # unknown multiplexer value: draw again
                    continue
            decode_vectors.append({"message": msg.name, "bytes": list(data), "decoded": dec})
    OUT.write_text(json.dumps({"source": DBC.name, "encode": encode_vectors, "decode": decode_vectors}, indent=1),
                   encoding="utf-8")
    print(f"wrote {len(encode_vectors)} encode + {len(decode_vectors)} decode vectors to {OUT.name}")


if __name__ == "__main__":
    main()
