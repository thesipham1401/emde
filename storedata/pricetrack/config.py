from __future__ import annotations

import os
from pathlib import Path

from dotenv import load_dotenv

load_dotenv()

ROOT = Path(__file__).resolve().parent.parent


def db_path() -> Path:
    raw = os.getenv("DB_PATH", "data/pricetrack.db")
    p = Path(raw)
    return p if p.is_absolute() else ROOT / p


def debug_raw() -> bool:
    return os.getenv("DEBUG_RAW", "0") == "1"


def delay_range() -> tuple[int, int]:
    raw = os.getenv("PER_PRODUCT_DELAY_SECONDS", "5,20")
    lo, hi = (int(x.strip()) for x in raw.split(","))
    return lo, hi
