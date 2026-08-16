# Thiết kế: Tool theo dõi lịch sử giá sàn TMĐT

Ngày: 2026-08-16
Trạng thái: đã duyệt, chờ lập kế hoạch triển khai

## 1. Vấn đề

Sàn TMĐT và web bán lẻ thường nâng giá niêm yết trước đợt khuyến mãi rồi công bố mức
giảm lớn. Người mua nhìn thấy "giảm 50%" nhưng số tiền thực trả có thể ngang bằng, thậm
chí cao hơn, mức giá thường ngày. Không có lịch sử giá thì không cách nào phân biệt.

Tool này tự thu thập giá thực theo thời gian cho những sản phẩm người dùng quan tâm, và
đối chiếu mức "sale" mà sàn công bố với mức giá sản phẩm thực sự được bán trong quá khứ.

## 2. Phạm vi

Trong phạm vi:

- Nguồn giá: Shopee, Lazada, Tiki, và web bán lẻ bất kỳ (cấu hình selector thủ công).
- Thu thập giá định kỳ, lưu trữ dài hạn.
- Phân tích: đáy lịch sử, trung vị, phát hiện khuyến mãi giả.
- Giao diện: Telegram bot (thêm/xem/xóa sản phẩm, nhận cảnh báo, xem biểu đồ).
- Chạy nền trên máy cá nhân Windows.

Ngoài phạm vi (không làm):

- So sánh giá giữa các sàn cho cùng một sản phẩm (bài toán đối sánh sản phẩm, phức tạp
  hơn nhiều lần và không phục vụ mục tiêu hiện tại).
- Tự động đặt hàng hoặc áp mã giảm giá.
- Web dashboard.
- Thu thập quy mô lớn (toàn bộ danh mục, hàng nghìn sản phẩm).

Quy mô mục tiêu: 10–50 sản phẩm được theo dõi đồng thời.

Tool phục vụ mục đích cá nhân, có giới hạn tần suất truy cập, không phát tán lại dữ liệu
thu thập được.

## 3. Quyết định nền tảng

| Hạng mục | Lựa chọn | Lý do |
|---|---|---|
| Ngôn ngữ | Python 3.11+ | Đồng bộ với các dự án hiện có trong workspace |
| Thu thập | HTTP-first (`curl_cffi`), fallback Playwright | 95% request đi đường nhanh; phần khó vẫn lấy được; sàn siết chống bot thì tool chỉ chậm đi chứ không hỏng |
| Lưu trữ | SQLite (chế độ WAL) | Một người dùng, vài chục nghìn dòng; không cần server DB |
| Giao diện | Telegram bot (`python-telegram-bot`) | Không cần mở app, nhận thông báo chủ động |
| Lập lịch | APScheduler, cùng event loop với bot | Một process duy nhất, không cần cron hệ điều hành |
| Biểu đồ | matplotlib, xuất PNG | Không cần frontend |
| Nơi chạy | Máy cá nhân Windows | IP nhà mạng Việt Nam ít bị sàn chặn hơn IP datacenter |

Chu kỳ thu thập: **6 giờ/lần**.

Mô hình người dùng: **nhiều người**. Bảng `watches` tách khỏi `products` theo `chat_id`,
cho phép nhiều người theo dõi cùng một sản phẩm với ngưỡng giá riêng.

## 4. Kiến trúc

Một process Python duy nhất chạy asyncio; Telegram bot và scheduler dùng chung event loop
và chung kết nối SQLite.

```
storedata/
  pricetrack/
    __init__.py
    __main__.py         # điểm khởi động: dựng DB, bot, scheduler
    config.py           # đọc .env, hằng số toàn cục
    models.py           # Product, PricePoint, Quote, Verdict, ProductRef
    db.py               # schema, migration, truy vấn
    adapters/
      base.py           # giao diện Adapter + registry resolve(url)
      tiki.py
      shopee.py
      lazada.py
      generic.py
    fetch/
      http.py           # phiên curl_cffi, backoff, ngắt mạch
      browser.py        # Playwright, fallback, thu hoạch cookie
    analysis.py         # thống kê + phán quyết
    alerts.py           # 4 loại cảnh báo, chống spam
    chart.py            # vẽ biểu đồ PNG
    scheduler.py        # định nghĩa job
    bot/
      main.py
      handlers.py
      formatting.py
  tests/
    fixtures/           # HTML/JSON thật, phục vụ test parse offline
  data/
    pricetrack.db
```

Ranh giới trách nhiệm:

- **adapters** chỉ biết biến một URL/response thành `Quote`. Không chạm DB, không chạm mạng
  ở tầng điều phối.
- **fetch** chỉ biết lấy nội dung về, xử lý chặn/thử lại. Không biết định dạng của sàn nào.
- **analysis** chỉ nhận một chuỗi `PricePoint` và trả về `Verdict`. Không biết mạng, không
  biết DB, không biết Telegram. Đây là phần logic dày nhất và cũng là phần test dễ nhất.
- **bot** chỉ hiển thị và nhận lệnh. Không chứa logic phân tích.

Mỗi lớp thay ruột được mà không ảnh hưởng lớp khác.

## 5. Lược đồ dữ liệu

```sql
CREATE TABLE products (
    id              INTEGER PRIMARY KEY,
    platform        TEXT    NOT NULL,   -- shopee | lazada | tiki | generic
    external_id     TEXT    NOT NULL,   -- shopee: "{shopid}_{itemid}"; generic: hash(url)
    url             TEXT    NOT NULL,
    name            TEXT,
    image_url       TEXT,
    selector_json   TEXT,               -- chỉ dùng cho platform = generic
    currency        TEXT    NOT NULL DEFAULT 'VND',
    active          INTEGER NOT NULL DEFAULT 1,
    created_at      INTEGER NOT NULL,
    last_checked_at INTEGER,
    fail_streak     INTEGER NOT NULL DEFAULT 0,
    UNIQUE (platform, external_id)
);

CREATE TABLE watches (
    id           INTEGER PRIMARY KEY,
    product_id   INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    chat_id      INTEGER NOT NULL,
    target_price REAL,                  -- NULL = không đặt ngưỡng
    target_armed INTEGER NOT NULL DEFAULT 1,  -- hysteresis cho cảnh báo ngưỡng
    created_at   INTEGER NOT NULL,
    UNIQUE (product_id, chat_id)
);

CREATE TABLE price_points (
    id         INTEGER PRIMARY KEY,
    product_id INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    ts         INTEGER NOT NULL,        -- unix epoch, UTC
    price      REAL    NOT NULL,        -- giá thực phải trả
    list_price REAL,                    -- giá gạch ngang do sàn công bố; NULL nếu không có
    in_stock   INTEGER NOT NULL DEFAULT 1,
    raw_json   TEXT                     -- lưu khi bật DEBUG_RAW, phục vụ gỡ lỗi parse
);
CREATE INDEX idx_pp_product_ts ON price_points (product_id, ts);

CREATE TABLE alerts_sent (
    id         INTEGER PRIMARY KEY,
    product_id INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    chat_id    INTEGER NOT NULL,
    kind       TEXT    NOT NULL,        -- all_time_low | fake_sale | target | digest
    price      REAL,
    ts         INTEGER NOT NULL
);
CREATE INDEX idx_alerts_lookup ON alerts_sent (product_id, chat_id, kind, ts);

CREATE TABLE fetch_failures (
    id         INTEGER PRIMARY KEY,
    product_id INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    ts         INTEGER NOT NULL,
    stage      TEXT    NOT NULL,        -- http | browser
    error      TEXT    NOT NULL
);
```

### 5.1 Quy tắc ghi giá (dedupe)

Chỉ chèn dòng mới vào `price_points` khi `price`, `list_price` **hoặc** `in_stock` khác
điểm gần nhất của sản phẩm đó. Mọi lần thu thập đều cập nhật `products.last_checked_at`.

Thu thập 6 giờ/lần trong một năm sinh ra 1460 lần đo trên mỗi sản phẩm, trong khi giá có
thể chỉ đổi vài chục lần. Ghi theo thay đổi giữ DB nhỏ và biểu đồ đúng bản chất (giá là
hàm bậc thang, không phải chuỗi điểm cách đều).

`list_price` phải nằm trong điều kiện, dù nó không phải giá thực trả. Dạng khuyến mãi giả
trắng trợn nhất là giữ nguyên giá bán và chỉ dựng thêm một mức giá gạch ngang cao hơn.
Nếu chỉ so `price` và `in_stock`, lần đo đó bị coi là trùng, `list_price` không bao giờ
được ghi, và mục 7.2 mất hoàn toàn khả năng phát hiện `SALE_ẢO` trong đúng kịch bản nó
sinh ra để bắt. Cạnh lên và cạnh xuống của biển giảm giá cũng chính là tín hiệu mà cảnh
báo `fake_sale` ở mục 8 dựa vào.

### 5.2 Vì sao tách `price` và `list_price`

`list_price` là con số sàn tự khai để quảng cáo mức giảm. `price` là số tiền thực trả.
Lưu cả hai mới đối chiếu được lời quảng cáo với thực tế — đây là dữ liệu cốt lõi để phát
hiện khuyến mãi giả.

## 6. Lớp thu thập

### 6.1 Giao diện adapter

```python
@dataclass(frozen=True)
class ProductRef:
    platform: str
    external_id: str
    url: str

@dataclass(frozen=True)
class Quote:
    price: Decimal
    list_price: Decimal | None
    name: str
    in_stock: bool
    image_url: str | None
    raw: dict

class Adapter(Protocol):
    platform: str
    def match(self, url: str) -> bool: ...
    def parse_ref(self, url: str) -> ProductRef: ...
    async def fetch_http(self, ref: ProductRef, session) -> Quote: ...
    async def fetch_browser(self, ref: ProductRef, page) -> Quote: ...
```

Adapter báo hiệu bị chặn bằng `BlockedError`; parse hỏng bằng `ParseError`. Cả hai đều
kích hoạt fallback trình duyệt.

Registry `resolve(url)` khớp theo hostname, mặc định trả `generic` nếu không sàn nào nhận.

### 6.2 Luồng lấy giá

```
fetch(product):
    thử adapter.fetch_http()
    nếu BlockedError | ParseError | captcha | giá rỗng:
        ghi fetch_failures(stage='http')
        thử adapter.fetch_browser()
        nếu thành công và sàn dùng cookie:
            thu hoạch cookie từ Playwright, nạp vào phiên HTTP để lần sau đi đường nhanh
    nếu cả hai thất bại:
        ghi fetch_failures(stage='browser')
        tăng products.fail_streak
        KHÔNG ghi price_points
```

Nguyên tắc bắt buộc: **thất bại thì không ghi gì vào `price_points`**. Một điểm giá 0 hay
None lọt vào lịch sử sẽ phá hỏng toàn bộ thống kê đáy và trung vị.

Thành công thì `fail_streak` về 0.

### 6.3 Kỷ luật chống chặn

- Giãn cách giữa hai sản phẩm: ngẫu nhiên **5–20 giây**. Không gửi hàng loạt.
- Chu kỳ 6 giờ, lệch ngẫu nhiên **±30 phút**. Không chạy đúng đầu giờ tròn.
- **Ngắt mạch**: 3 lần nhận HTTP 429 liên tiếp trên cùng một sàn thì tạm dừng sàn đó
  **2 giờ**.
- User-agent và bộ header **cố định theo phiên**, không đổi ngẫu nhiên mỗi request. Một
  client đổi user-agent liên tục là dấu hiệu bot rõ ràng hơn là một client ổn định.
- Playwright dùng chung một trình duyệt, mở/đóng tab theo nhu cầu, giữ profile bền để
  cookie và local storage sống qua các lần chạy.

### 6.4 Trang web tùy chọn (generic)

Khi thêm một URL không thuộc sàn nào, thử theo thứ tự:

1. **JSON-LD `schema.org/Offer`** — đọc trường `price`, `priceCurrency`, `availability`.
   Rất nhiều site thương mại nhúng sẵn khối này; độ chính xác cao hơn hẳn dò CSS.
2. **Heuristic biểu thức chính quy tiền tệ** — tìm chuỗi dạng `1.234.000₫` / `1.234.000 đ`
   trong khối nội dung chính, đề xuất cho người dùng xác nhận.
3. **CSS selector do người dùng cung cấp** — bot hỏi, lưu vào `selector_json`.

`selector_json` có dạng:

```json
{"strategy": "jsonld" | "css", "selector": ".product-price", "attr": null}
```

## 7. Phân tích

### 7.1 Thống kê có trọng số thời gian

Trên mỗi cửa sổ (30 ngày, 90 ngày, toàn bộ), tính min, max, trung vị và percentile của giá
hiện tại — **có trọng số theo thời gian**, không phải theo số điểm.

Vì `price_points` chỉ ghi khi giá đổi, một mức giá tồn tại 60 ngày và một đợt flash sale
kéo dài 2 giờ đều là **một dòng**. Tính trung vị theo số dòng sẽ khiến các đợt sale ngắn có
sức nặng ngang mức giá thường ngày, làm sai lệch toàn bộ kết luận.

Cách tính: dựng các khoảng `[ts_i, ts_{i+1})` với mức giá `price_i`, cắt theo biên cửa sổ,
lấy độ dài khoảng làm trọng số. Khoảng cuối kéo dài tới thời điểm hiện tại. Các điểm có
`in_stock = 0` bị loại khỏi thống kê (hết hàng thì mức giá hiển thị không phản ánh giao
dịch thực).

### 7.2 Phán quyết

Xét theo thứ tự, trả về phán quyết đầu tiên khớp:

| Phán quyết | Điều kiện |
|---|---|
| `CHƯA_ĐỦ_DỮ_LIỆU` | dưới 10 điểm giá **hoặc** dưới 7 ngày theo dõi |
| `SALE_ẢO` | `list_price > price` (sàn đang treo giảm giá) **và** `price >= median_90d` |
| `ĐÁY_THẬT` | `price <= min_all_time * 1.005` |
| `GIÁ_TỐT` | percentile theo thời gian của giá hiện tại `<= 30%`, nghĩa là trong 90 ngày qua sản phẩm được bán ở mức bằng hoặc rẻ hơn giá hôm nay trong không quá 30% thời gian |
| `BÌNH_THƯỜNG` | còn lại |

`CHƯA_ĐỦ_DỮ_LIỆU` phải đứng đầu và không được bỏ qua. Trong tuần đầu tool chỉ có vài điểm
giá; nếu nó tuyên bố "đáy lịch sử" thì đó là kết luận vô căn cứ và người dùng sẽ mất niềm
tin ngay từ đầu. Trạng thái này hiển thị rõ số ngày đã theo dõi.

`SALE_ẢO` xếp trước `ĐÁY_THẬT` là có chủ đích: khi sàn đang treo giảm giá mà giá vẫn ở
mức trung vị trở lên, thông tin người dùng cần là lời cảnh báo, không phải một nhãn tích
cực.

Phán quyết trả kèm bằng chứng số để bot dựng câu, ví dụ:

> Sàn báo giảm 45% từ 2.000.000₫. Nhưng trong 90 ngày qua, món này chưa từng được bán trên
> 1.150.000₫, và mức "sale" hôm nay là 1.190.000₫ — cao hơn giá thường ngày.

## 8. Cảnh báo

| Loại | Điều kiện kích hoạt | Cơ chế chống spam |
|---|---|---|
| `all_time_low` | giá mới thấp hơn đáy cũ ít nhất 1% | không gửi lại trong 12 giờ |
| `fake_sale` | **chuyển trạng thái** từ không-sale sang đang-treo-sale, và phán quyết là `SALE_ẢO` | chỉ bắn ở cạnh lên; không lặp trong suốt thời gian đợt sale |
| `target` | `price <= watches.target_price` và `target_armed = 1` | bắn xong đặt `target_armed = 0`; chỉ đặt lại `1` khi giá vượt lên trên ngưỡng ít nhất 5% |
| `digest` | 09:00 thứ Hai hàng tuần (giờ máy) | — |

Hysteresis ở `target` là điều kiện sống còn: giá dao động sát ngưỡng sẽ khiến bot bắn liên
tục mỗi chu kỳ nếu thiếu nó, và người dùng sẽ tắt bot.

`digest` gửi mỗi `chat_id` một bản tổng hợp: mọi sản phẩm đang theo dõi, giá hiện tại,
phán quyết, thay đổi so với tuần trước, kèm biểu đồ của những sản phẩm có biến động lớn nhất.

Mọi lần gửi đều ghi vào `alerts_sent`.

## 9. Giao diện bot

| Lệnh | Hành vi |
|---|---|
| `/add <url> [giá mục tiêu]` | Nhận diện sàn, **thu thập ngay một lần để xác thực**, lưu sản phẩm + watch, trả về thẻ sản phẩm |
| `/list` | Danh sách đang theo dõi: tên, giá hiện tại, phán quyết, ngày theo dõi |
| `/check <id>` | Phán quyết chi tiết + biểu đồ ngay lập tức |
| `/target <id> <giá>` | Đặt/đổi ngưỡng, đặt lại `target_armed = 1` |
| `/remove <id>` | Xóa watch; sản phẩm không còn ai theo dõi thì đặt `active = 0` (giữ lịch sử) |
| `/digest` | Gửi báo cáo tổng hợp ngay |

`/add` thu thập ngay một lần thay vì chờ chu kỳ kế tiếp: link sai hoặc sàn chặn thì người
dùng biết trong vài giây, không phải chờ 6 tiếng mới phát hiện.

Chỉ các `chat_id` nằm trong `ALLOWED_CHAT_IDS` được sử dụng bot.

## 10. Biểu đồ

matplotlib, xuất PNG, gửi kèm tin nhắn Telegram.

- **Kiểu bậc thang** (`drawstyle='steps-post'`). Giá giữ nguyên giữa hai lần thu thập rồi
  nhảy, không trượt tuyến tính. Vẽ đường nối xiên là hiển thị dữ liệu không tồn tại.
- Đường ngang: trung vị 90 ngày, để mắt thường thấy ngay đợt "sale" nằm trên hay dưới mức
  thường ngày.
- Đánh dấu điểm đáy lịch sử.
- Tô nền các khoảng thời gian sàn treo giảm giá (`list_price > price`).
- Trục tiền tệ định dạng Việt Nam (`1.190.000₫`).

## 11. Xử lý lỗi

| Tình huống | Xử lý |
|---|---|
| Thu thập thất bại | Ghi `fetch_failures`, tăng `fail_streak`, không ghi giá |
| `fail_streak >= 5` | Nhắn cho người theo dõi: sản phẩm có thể đã bị gỡ hoặc adapter đã hỏng; đặt `active = 0` |
| Hết hàng nhưng còn hiển thị giá | Ghi `price_point` với `in_stock = 0`; loại khỏi thống kê |
| Hết hàng và không có giá | Không ghi `price_point`, chỉ cập nhật `last_checked_at` |
| Sàn trả giá lệch quá 80% so với điểm gần nhất | Ghi bình thường nhưng gắn cờ trong log; nhiều khả năng là parse sai hoặc đổi biến thể sản phẩm |
| Máy tắt qua chu kỳ | APScheduler dùng `misfire_grace_time`; khởi động lại chạy một lượt thu thập bù |
| SQLite khóa | Bật WAL; bot và scheduler cùng process nên tranh chấp ở mức tối thiểu |

## 12. Cấu hình

Đọc từ `.env` (không commit):

```
TELEGRAM_BOT_TOKEN=
ALLOWED_CHAT_IDS=123456789
CRAWL_INTERVAL_HOURS=6
CRAWL_JITTER_MINUTES=30
PER_PRODUCT_DELAY_SECONDS=5,20
DB_PATH=data/pricetrack.db
PLAYWRIGHT_PROFILE_DIR=data/browser_profile
DEBUG_RAW=0
```

## 13. Triển khai trên Windows

Một lệnh khởi động duy nhất: `python -m pricetrack`.

Đăng ký Windows Task Scheduler chạy khi đăng nhập, có tùy chọn khởi động lại khi lỗi. Máy
tắt thì mất một vài điểm đo — chấp nhận được ở chu kỳ 6 giờ, và lượt thu thập bù lúc khởi
động lấp phần lớn khoảng trống.

## 14. Kiểm thử

| Lớp | Cách test |
|---|---|
| adapters | Lưu HTML/JSON thật vào `tests/fixtures/`, test parse **offline**. Không phụ thuộc mạng, không tiêu tốn hạn mức truy cập khi chạy test |
| analysis | Test thuần logic với chuỗi giá tự dựng: sale ảo, đáy thật, thiếu dữ liệu, trọng số thời gian, ranh giới cửa sổ |
| alerts | Test cooldown, cạnh lên của `fake_sale`, hysteresis của `target` |
| db | Test quy tắc dedupe, cascade khi xóa |
| bot | Đối tượng update giả, kiểm tra định dạng đầu ra |
| liên thông thật | Một test smoke đánh dấu `@pytest.mark.network`, chạy thủ công, không nằm trong bộ test mặc định |

`analysis.py` và `alerts.py` là nơi lỗi gây hại nhất (kết luận sai về tiền bạc) và cũng là
nơi dễ test nhất — độ phủ ở hai file này phải cao.

## 15. Thứ tự triển khai

**Giai đoạn 1 — Nền tảng.** `db.py`, `models.py`, `analysis.py`, adapter Tiki, một CLI tối
giản để thêm/thu thập/xem. Kèm bộ test đầy đủ cho analysis.
Tiki dễ lấy dữ liệu nhất; hoàn thành giai đoạn này là chứng minh toàn bộ đường ống chạy
được, từ URL đến phán quyết.

**Giai đoạn 2 — Dùng được thật.** Telegram bot, scheduler, biểu đồ, cả 4 loại cảnh báo.
Kết thúc giai đoạn này tool đã hữu ích và bắt đầu tích lũy lịch sử thật.

**Giai đoạn 3 — Shopee.** Adapter Shopee, lớp Playwright fallback, thu hoạch cookie.
Đây là phần khó nhất, làm sau khi khung đã chắc. Làm Shopee đầu tiên là cái bẫy quen
thuộc: sa lầy nhiều ngày vào chống bot trong khi chưa có gì chạy được.

**Giai đoạn 4 — Mở rộng.** Adapter Lazada, adapter generic với JSON-LD và selector.

Lịch sử giá bắt đầu tích lũy ngay khi giai đoạn 2 xong, nên càng sớm đến đó càng sớm có dữ
liệu để phân tích.

## 16. Nợ kỹ thuật chuyển sang giai đoạn 2

Những mục dưới đây được phát hiện trong quá trình review giai đoạn 1 và cố ý hoãn lại,
không phải bỏ sót. Phải xử lý trước hoặc trong lúc dựng Telegram bot.

**Kết nối SQLite và luồng.** `db.connect` đã đặt `check_same_thread=False` để phục vụ
`asyncio.to_thread`, nhưng mọi hàm ghi trong `db.py` đều tự `commit()`. Với một kết nối
dùng chung, `commit()` của luồng này sẽ đẩy luôn DML đang treo của luồng kia. Trước khi
gắn scheduler, phải chọn một trong hai: khoá cấp module quanh mọi hàm ghi, hoặc cấp
connection riêng cho từng luồng. Hệ quả kéo theo: chuỗi "ghi giá → xét cảnh báo → chèn
`alerts_sent`" hiện không gộp được vào một giao dịch, trong khi cơ chế chống trùng cảnh
báo ở mục 8 dựa vào đúng tính nguyên tử đó.

**`Assessment` chưa biết hàng còn bán hay không.** `assess` lấy điểm còn hàng gần nhất làm
giá hiện tại, nhưng không truyền thông tin đó ra ngoài. Vì vậy `describe()` có thể tuyên bố
"ĐÁY THẬT" cho món đã ngừng bán nhiều tháng, và cảnh báo `all_time_low` ở mục 8 sẽ bắn cho
hàng không mua được. Cần thêm `in_stock` và `as_of_ts` vào `Assessment`, rồi cho cả
`describe()` lẫn cổng cảnh báo đọc chúng.

**Cột `active` đang mang hai nghĩa xung đột.** Mục 11 dùng nó với nghĩa "adapter hỏng, ngừng
thu thập"; mục 9 lệnh `/remove` lại dùng nó với nghĩa "không còn ai theo dõi". Thêm nữa,
`runner.fetch_product` đặt `active = 1` sau mỗi lần thành công, nên một sản phẩm đã bị gỡ
sẽ tự hồi sinh. Phải tách thành hai khái niệm trước khi làm `/remove`.

**Thiếu cửa sổ 30 ngày.** Mục 7.1 nêu ba cửa sổ 30/90/toàn bộ, giai đoạn 1 mới có 90 và
toàn bộ. Biểu đồ và báo cáo tuần sẽ cần cửa sổ 30 ngày cùng mức chênh tuần-trên-tuần, hiện
chưa có gì sinh ra con số đó.

**Không có đường xoá ngưỡng giá.** `add_watch` dùng `COALESCE` để lệnh `add` không vô tình
xoá mất ngưỡng người dùng đã đặt, nhưng hệ quả là `None` mang nghĩa "giữ nguyên" và không
còn cách nào gỡ ngưỡng. Cần một sentinel hoặc một hàm `clear_watch_target` riêng.

**Phân loại lỗi cần chuyển chỗ.** Các lớp ngoại lệ vẫn nằm trong `adapters/base.py` và
`fetch/http.py` phải import ngược lên nó, đảo chiều phân lớp ở mục 4. Ngoài ra
`runner._fail` luôn ghi `stage = "http"` kể cả khi lỗi đến từ `UnsupportedSite`. Cả hai
cần xử lý khi thêm nhánh trình duyệt ở giai đoạn 3, vốn phân biệt http và browser.

## 17. Rủi ro

| Rủi ro | Mức | Giảm thiểu |
|---|---|---|
| Shopee siết chống bot | Cao | Fallback Playwright; kiến trúc adapter khoanh vùng thiệt hại vào một file |
| Sàn đổi cấu trúc JSON/DOM | Trung bình | Fixture test phát hiện sớm; `fail_streak` cảnh báo chủ động |
| Máy cá nhân tắt, dữ liệu đứt quãng | Trung bình | Thống kê có trọng số thời gian vốn không đòi hỏi điểm đo cách đều |
| Dữ liệu ban đầu quá mỏng, kết luận sai | Cao | Phán quyết `CHƯA_ĐỦ_DỮ_LIỆU` chặn mọi kết luận sớm |
| IP bị chặn | Trung bình | Giãn cách ngẫu nhiên, ngắt mạch, header ổn định |
