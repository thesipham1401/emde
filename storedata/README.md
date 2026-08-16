# pricetrack — theo dõi lịch sử giá sàn thương mại điện tử

Sàn hay nâng giá gạch ngang trước đợt khuyến mãi để mức giảm trông lớn hơn thực tế, hoặc
treo biển "sale" lên một mức giá không hề đổi. Không có lịch sử giá thì không cách nào
phân biệt.

Tool này tự thu thập **giá thực trả** theo thời gian cho những sản phẩm bạn quan tâm, rồi
đối chiếu mức "sale" sàn công bố với mức giá sản phẩm thực sự được bán trong quá khứ.

> **Trạng thái hiện tại: giai đoạn 1.** Mới hỗ trợ **Tiki**, chưa có Telegram bot và chưa
> có cảnh báo tự động — hai thứ đó thuộc giai đoạn 2. Xem [Giới hạn](#giới-hạn-hiện-tại).

---

## Việc quan trọng nhất phải làm hôm nay

Tool không có sẵn lịch sử giá của bất kỳ sản phẩm nào. Nó chỉ biết những gì nó tự thu thập
được kể từ lúc bạn bật lên. **Càng bật muộn, càng lâu mới có dữ liệu để phán.**

Vì vậy thứ tự đúng là: thêm sản phẩm quan tâm vào **trước**, hẹn giờ chạy nền **ngay**, rồi
mới quay lại xem sau vài tuần. Đừng chờ đến sát đợt 11.11 mới cài — lúc đó đã muộn.

---

## Cài đặt

Yêu cầu Python 3.11 trở lên. Từ thư mục `storedata`:

```bash
python -m pip install -e ".[dev]"
```

Kiểm tra:

```bash
python -m pytest -q          # 136 passed, 1 deselected
python -m pricetrack --help
```

Cơ sở dữ liệu mặc định nằm ở `data/pricetrack.db`, tự tạo trong lần chạy đầu.

---

## Bốn lệnh

### `add` — thêm sản phẩm để theo dõi

```bash
python -m pricetrack add "https://tiki.vn/dien-thoai-oppo-p279075921.html"
```

```
#1 Điện Thoại Oppo A6t 4GB/128GB - Hàng Chính Hãng — 5.349.000₫
```

Lệnh này lấy giá ngay một lần để xác thực link, nên link sai hoặc sàn chặn thì bạn biết
trong vài giây chứ không phải chờ 6 tiếng.

Đặt luôn ngưỡng giá muốn được báo:

```bash
python -m pricetrack add "https://tiki.vn/...-p279075921.html" --target 5000000
```

Thêm lại cùng một URL là an toàn — sản phẩm không bị nhân đôi, và ngưỡng giá đã đặt trước
đó **không** bị xoá.

### `fetch` — thu thập giá ngay

```bash
python -m pricetrack fetch          # tất cả sản phẩm đang theo dõi
python -m pricetrack fetch --id 3   # chỉ một sản phẩm
```

```
#1 Điện Thoại Oppo A6t 4GB/128GB - Hàng Chính Hãng: 5.349.000₫ (không đổi)
Xong 1/1 sản phẩm.
```

`ghi mới` nghĩa là có thay đổi và đã lưu thành một điểm lịch sử. `không đổi` nghĩa là giá,
giá gạch ngang và tình trạng hàng đều y nguyên, nên không ghi thêm dòng nào — đó là chủ ý
thiết kế, không phải lỗi.

Giữa hai sản phẩm, tool nghỉ ngẫu nhiên 5–20 giây để không bắn một loạt request vào sàn.
Thu thập 30 món sẽ mất vài phút, đó là bình thường.

### `list` — xem toàn cảnh

```bash
python -m pricetrack list
```

```
#  1   5.349.000₫  CHƯA_ĐỦ_DỮ_LIỆU  Điện Thoại Oppo A6t 4GB/128GB
#  2   1.190.000₫  SALE_ẢO          Bàn phím cơ ABC
#  3     890.000₫  ĐÁY_THẬT         Tai nghe XYZ
```

### `show` — lịch sử đầy đủ và phán quyết

```bash
python -m pricetrack show 1
```

```
#1 Điện Thoại Oppo A6t 4GB/128GB - Hàng Chính Hãng
https://tiki.vn/dien-thoai-oppo-p279075921.html

  2026-08-16 18:05    5.349.000₫  gốc 5.490.000₫

CHƯA_ĐỦ_DỮ_LIỆU
Chưa đủ dữ liệu để kết luận. Mới theo dõi 0 ngày với 1 điểm giá; cần tối thiểu 7 ngày và 10 điểm.
```

Cột `gốc` là giá gạch ngang sàn tự khai. Đây chính là con số dùng để vạch mặt sale ảo.

---

## Đọc phán quyết

| Phán quyết | Nghĩa là gì |
|---|---|
| `CHƯA_ĐỦ_DỮ_LIỆU` | Chưa đủ căn cứ. Hoặc mới theo dõi dưới 7 ngày / dưới 10 điểm giá, hoặc lần ghi nhận còn hàng gần nhất đã cũ hơn 90 ngày. |
| `SALE_ẢO` | Sàn đang treo giảm giá, **nhưng** giá sale vẫn từ trung vị 90 ngày trở lên. Nói cách khác: không rẻ hơn ngày thường. |
| `ĐÁY_THẬT` | Thấp nhất kể từ khi bắt đầu theo dõi (dung sai 0,5%). |
| `GIÁ_TỐT` | Nằm trong nhóm 30% thời gian rẻ nhất của 90 ngày qua, nhưng chưa phải đáy. |
| `BÌNH_THƯỜNG` | Ngang mức thường ngày. |

Ba điều đáng biết về cách tool suy luận:

**Nó không phán bừa khi thiếu dữ liệu.** `CHƯA_ĐỦ_DỮ_LIỆU` chặn mọi kết luận khác. Tuần
đầu tool sẽ chỉ nói "chưa đủ dữ liệu" — đó là hành vi đúng, không phải hỏng.

**`SALE_ẢO` được ưu tiên hơn `ĐÁY_THẬT`.** Khi sàn treo biển giảm giá mà giá vẫn từ trung
vị trở lên, thứ bạn cần đọc là lời cảnh báo, không phải một cái nhãn tích cực.

**Thống kê cân theo thời gian, không theo số lần đo.** Tool chỉ ghi một dòng khi giá đổi,
nên một mức giá đứng yên 60 ngày và một đợt flash sale 2 tiếng đều là *một dòng*. Nếu tính
trung vị theo số dòng, đợt sale chớp nhoáng sẽ có sức nặng ngang giá thường ngày và kết
luận sẽ sai. Mỗi mức giá được cân theo đúng khoảng thời gian nó tồn tại.

---

## Chạy nền tự động (bắt buộc, nếu muốn tool có ích)

Chu kỳ khuyến nghị: **6 giờ một lần**.

Tạo file `run-fetch.cmd` trong `storedata` (đã có sẵn trong repo):

```bat
@echo off
cd /d "%~dp0"
python -m pricetrack fetch >> "data\fetch.log" 2>&1
```

Đăng ký với Windows Task Scheduler:

```
schtasks /create /tn "pricetrack" /tr "d:\Embedded\storedata\run-fetch.cmd" /sc hourly /mo 6 /f
```

Nếu đường dẫn của bạn có dấu cách, bọc thêm một lớp nháy đơn cho toàn bộ `/tr`:
`/tr "'C:\Program Files\...\run-fetch.cmd'"`.

Kiểm tra và chạy thử ngay:

```
schtasks /query /tn "pricetrack"
schtasks /run   /tn "pricetrack"
type data\fetch.log
```

Xoá khi không cần: `schtasks /delete /tn "pricetrack" /f`

Vài lưu ý:

- **Máy tắt thì bỏ lỡ vài lần đo, không sao.** Thống kê cân theo thời gian nên không đòi
  hỏi các điểm đo cách đều nhau.
- **Nên bật "Random delay" cho task** trong giao diện Task Scheduler (thẻ *Triggers* →
  *Delay task for up to*). Chạy đúng boong đầu giờ tròn mỗi ngày là một dấu hiệu bot dễ
  nhận ra. Giai đoạn 2 sẽ tự lo phần lệch giờ ngẫu nhiên này.
- **IP nhà mạng Việt Nam là lợi thế.** Đừng chuyển sang chạy trên VPS nước ngoài hay
  GitHub Actions — IP datacenter bị các sàn soi kỹ hơn nhiều.

---

## Cấu hình

Sao chép `.env.example` thành `.env` rồi sửa. File `.env` không được commit.

| Biến | Mặc định | Ý nghĩa |
|---|---|---|
| `DB_PATH` | `data/pricetrack.db` | Vị trí cơ sở dữ liệu |
| `PER_PRODUCT_DELAY_SECONDS` | `5,20` | Khoảng nghỉ ngẫu nhiên giữa hai sản phẩm, tính bằng giây |
| `DEBUG_RAW` | `0` | Đặt `1` để lưu nguyên payload JSON của sàn vào DB, phục vụ gỡ lỗi khi parse sai. Làm DB phình nhanh — chỉ bật khi cần. |

Muốn dùng nhiều cơ sở dữ liệu tách biệt thì truyền `--db` cho từng lệnh:

```bash
python -m pricetrack --db data/thu-nghiem.db list
```

---

## Giới hạn hiện tại

Những thứ **chưa** có, đã nằm trong kế hoạch giai đoạn 2 và 3:

- **Chỉ hỗ trợ Tiki.** Shopee và Lazada thuộc giai đoạn 3 vì cần lớp trình duyệt vượt
  chống bot. Đưa URL sàn khác vào, tool sẽ báo `Chưa hỗ trợ trang này`.
- **Không có cảnh báo tự động.** Ngưỡng `--target` đã được lưu vào cơ sở dữ liệu nhưng
  chưa có gì gửi thông báo. Hiện phải tự chạy `list` để xem.
- **Không có biểu đồ.** Giai đoạn 2 sẽ vẽ biểu đồ bậc thang kèm đường trung vị 90 ngày.
- **Không so giá chéo giữa các sàn.** Đây là bài toán đối sánh sản phẩm, cố ý nằm ngoài
  phạm vi.

Chi tiết thiết kế và các khoản nợ kỹ thuật: `docs/superpowers/specs/2026-08-16-price-history-tracker-design.md`

---

## Xử lý sự cố

**Sản phẩm biến mất khỏi `list`.** Sau 5 lần lấy giá thất bại liên tiếp, tool tự ngưng theo
dõi sản phẩm đó và `list` chỉ hiện những sản phẩm đang hoạt động. Lệnh `fetch` in cảnh báo
ngay lúc điều này xảy ra, nên hãy xem `data\fetch.log`. Bật lại bằng cách chạy
`python -m pricetrack fetch --id <số>` — nếu lấy được giá, sản phẩm sẽ tự hoạt động trở
lại. Nếu vẫn hỏng, nhiều khả năng sản phẩm đã bị gỡ khỏi sàn.

**`Chưa hỗ trợ trang này`.** URL không thuộc Tiki, hoặc thiếu phần mã sản phẩm dạng
`-p12345678.html`. Hãy lấy URL trực tiếp từ trang sản phẩm chứ đừng lấy từ ô tìm kiếm.

**Lỗi `UnicodeEncodeError` khi tự viết script.** Console Windows mặc định dùng cp1252,
không mã hoá được tiếng Việt lẫn ký tự `₫`. Bản thân CLI đã tự xử lý; nếu bạn viết script
riêng gọi vào `pricetrack`, hãy gọi `cli._use_utf8_console()` trước khi in.

**Muốn biết tại sao một phán quyết lại như vậy.** `show <id>` in toàn bộ lịch sử giá kèm
câu giải thích có số liệu cụ thể — trung vị 90 ngày, đáy từng ghi nhận, số ngày theo dõi.

---

## Phát triển

```bash
python -m pytest -q                # bộ test mặc định, chạy offline
python -m pytest -m network -v     # test gọi API Tiki thật, chạy thủ công
```

Test parse chạy trên payload thật lưu trong `tests/fixtures/`, nên không phụ thuộc mạng và
không tiêu tốn hạn mức truy cập của sàn.

Kiến trúc, quyết định thiết kế và lý do đằng sau chúng nằm trong `docs/superpowers/`.
