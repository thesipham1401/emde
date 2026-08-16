from __future__ import annotations

from .base import (
    Adapter,
    BlockedError,
    FetchError,
    NotFoundError,
    ParseError,
    UnsupportedSite,
)

_ADAPTERS: list[Adapter] = []

__all__ = [
    "Adapter",
    "BlockedError",
    "FetchError",
    "NotFoundError",
    "ParseError",
    "UnsupportedSite",
    "register",
    "resolve",
    "by_platform",
]


def register(adapter: Adapter) -> None:
    _ADAPTERS.append(adapter)


def resolve(url: str) -> Adapter:
    for adapter in _ADAPTERS:
        if adapter.match(url):
            return adapter
    raise UnsupportedSite(f"Chưa hỗ trợ trang này: {url}")


def by_platform(platform: str) -> Adapter:
    for adapter in _ADAPTERS:
        if adapter.platform == platform:
            return adapter
    raise UnsupportedSite(f"Không có adapter cho sàn: {platform}")


from .tiki import TikiAdapter  # noqa: E402  (đặt cuối file để tránh import vòng)

register(TikiAdapter())
