from __future__ import annotations

from decimal import Decimal

import pytest

from pricetrack import adapters
from pricetrack.adapters.base import UnsupportedSite
from pricetrack.models import ProductRef, Quote


class FakeAdapter:
    platform = "fake"

    def match(self, url: str) -> bool:
        return "fake.test" in url

    def parse_ref(self, url: str) -> ProductRef:
        return ProductRef("fake", "1", url)

    def fetch_http(self, ref, session) -> Quote:
        return Quote(Decimal("1"), None, "x", True, None, {})


@pytest.fixture()
def registry(monkeypatch):
    monkeypatch.setattr(adapters, "_ADAPTERS", [])
    adapters.register(FakeAdapter())
    return adapters


def test_resolve_finds_matching_adapter(registry):
    assert registry.resolve("https://fake.test/p/1").platform == "fake"


def test_resolve_raises_for_unknown_site(registry):
    with pytest.raises(UnsupportedSite):
        registry.resolve("https://khong-ho-tro.example/abc")


def test_by_platform_finds_adapter(registry):
    assert registry.by_platform("fake").platform == "fake"


def test_by_platform_raises_for_unknown(registry):
    with pytest.raises(UnsupportedSite):
        registry.by_platform("khong-co")


def test_error_hierarchy():
    from pricetrack.adapters.base import BlockedError, FetchError, ParseError

    assert issubclass(BlockedError, FetchError)
    assert issubclass(ParseError, FetchError)
    assert issubclass(UnsupportedSite, FetchError)
