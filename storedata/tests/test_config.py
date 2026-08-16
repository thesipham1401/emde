from __future__ import annotations

from pathlib import Path

from pricetrack import config


def test_delay_range_doc_default(monkeypatch):
    monkeypatch.delenv("PER_PRODUCT_DELAY_SECONDS", raising=False)
    assert config.delay_range() == (5, 20)


def test_delay_range_reads_env(monkeypatch):
    monkeypatch.setenv("PER_PRODUCT_DELAY_SECONDS", "2,7")
    assert config.delay_range() == (2, 7)


def test_debug_raw_off_by_default(monkeypatch):
    monkeypatch.delenv("DEBUG_RAW", raising=False)
    assert config.debug_raw() is False


def test_debug_raw_on(monkeypatch):
    monkeypatch.setenv("DEBUG_RAW", "1")
    assert config.debug_raw() is True


def test_db_path_is_absolute(monkeypatch):
    monkeypatch.setenv("DB_PATH", "data/test.db")
    p = config.db_path()
    assert isinstance(p, Path)
    assert p.is_absolute()
    assert p.name == "test.db"
