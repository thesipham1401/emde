from __future__ import annotations

from ..adapters.base import BlockedError, NotFoundError

BLOCK_STATUSES = {403, 429, 503}
NOT_FOUND_STATUSES = {404, 410}


class HttpSession:
    """Phiên HTTP giả TLS fingerprint của Chrome.

    Mọi phản hồi bất thường đều quy về BlockedError: ở giai đoạn 3, đó chính
    là tín hiệu để chuyển sang lấy giá bằng trình duyệt.
    """

    def __init__(
        self,
        impersonate: str = "chrome",
        timeout: int = 20,
        session=None,
    ) -> None:
        if session is not None:
            self._session = session
        else:
            from curl_cffi import requests

            self._session = requests.Session(impersonate=impersonate, timeout=timeout)

    def get_json(
        self,
        url: str,
        params: dict | None = None,
        headers: dict | None = None,
    ) -> dict:
        response = self._session.get(url, params=params, headers=headers)
        status = response.status_code
        if status in NOT_FOUND_STATUSES:
            # Sản phẩm không còn tồn tại: không phải bị chặn, đừng thử lại bằng trình duyệt.
            raise NotFoundError(f"{url} trả về HTTP {status}")
        if status >= 400:
            raise BlockedError(f"{url} trả về HTTP {status}", status=status)
        try:
            return response.json()
        except Exception as exc:
            raise BlockedError(
                f"{url} không trả JSON (nhiều khả năng là trang captcha): {exc}"
            ) from exc

    def close(self) -> None:
        self._session.close()
