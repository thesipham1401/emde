# Ghi chú ticket

Mỗi ticket hoặc lỗi thật thì viết một file, ngay khi đóng ticket. Mục tiêu là khoảng 10 phút.

## Viết
1. Copy `TEMPLATE.md` thành `YYYY-MM-DD-<module>-<trieu-chung>.md`. Ngày là ngày viết ghi chú, về sau không đổi tên file
2. Điền, xem `EXAMPLE-*.md` để biết độ dài vừa phải
3. **Đang vội** thì chỉ cần phần YAML, **Root cause**, **Ask first** và **Lesson**. Các mục khác để trống được
4. Ticket chưa xong hẳn: vẫn viết, đặt `status` và `follow_up`. Khi có fix thật thì sửa lại chính file đó: `closed`, `status`, xóa `follow_up`

Cách chọn khi phân vân:

| Trường | Quy tắc |
|---|---|
| `module` | Đầu tiên là nơi **phải sửa** (sửa nhiều nơi thì chọn nơi lỗi bắt nguồn), sau đó là nơi thấy triệu chứng và module liên quan. Lỗi thấy ở Dio, sửa ở Port: `[Port, Dio]` |
| `root_cause_type` | Đầu tiên là thứ **phải sửa để hết hẳn**, sau đó là yếu tố góp phần. Thống kê chỉ đếm giá trị đầu |
| `config` hay `customer-usage` | Giá trị cấu hình sai là `config`. Gọi API sai cách hoặc sai thứ tự là `customer-usage` |
| `unknown` | Không tái hiện được, hoặc chưa tìm ra. Thường đi với `status: watching` |
| `watching` | Luôn đặt hạn: `follow_up: 2027-05-26 chưa lặp lại thì đóng`. Đến hạn mà không gặp lại thì xóa `follow_up` và đổi thành `closed` |
| `hours` | Chỉ giờ của bạn. Giờ của đồng nghiệp ghi thành lời trong How it was found, không ghi vào ngoặc của "Hướng sai (3h)" |

## Tìm khi có ticket mới
Chạy trong thư mục này (cần Python 3.8 trở lên):
```bash
python notes.py find Spi 0xFF baud
python notes.py find CAN mất frame
```
- Không cần gõ dấu. Ghi chú khớp nhiều từ nhất đứng trước, kèm Lesson
- Từ viết HOA (`CAN`, `SPI`) khớp nguyên từ, để `CAN` không trúng chữ "cần"
- Ghi chú lẫn tiếng Anh và tiếng Việt: không thấy thì thử từ của ngôn ngữ kia, hoặc tên API

Ô Search của VS Code và `rg` cũng dùng được, nhờ file `.ignore`. **Đừng xóa file đó**: không có nó thì chúng bỏ qua mọi ghi chú thật mà không báo gì.

## Mỗi tháng xem lại 15 phút
```bash
python notes.py review 2027-02     # bỏ tháng để xem tất cả
```
1. **Cần theo dõi**: làm việc quá hạn, cập nhật ghi chú đã có fix
2. **Hướng sai** và **loại nguyên nhân**: mục đứng đầu là chỗ cần học hoặc tự động hóa. Vài ticket thì chưa nói lên điều gì, hãy xem theo quý
3. **Ask first**: câu hỏi nào lặp lại thì đưa vào mẫu tiếp nhận lỗi (`../issue_intake/2_MODULES.txt`)
4. **Reuse còn trống**: làm một việc, hoặc xóa nếu thấy không đáng
5. **Ghi chú cần bổ sung**: sửa trước khi tin các con số ở trên

Ticket được tính vào **tháng đóng**, chưa đóng thì tính vào tháng mở. Vì vậy số của tháng cũ có thể đổi khi bạn đóng một ticket mở từ tháng đó.

Sửa `notes.py` thì chạy lại `python test_notes.py`.

## Dữ liệu mật
Ghi chú ticket thật chứa dữ liệu của khách. **Hãy lưu trên máy công ty**, không lưu ở repo cá nhân và không đưa cho AI nếu chưa được phép. Bỏ tên khách không làm ghi chú hết mật.

- **Không ghi vào ghi chú:** tên khách, tên người, tên dự án. Dùng mã `KH-01`, `KH-02`; bảng mã ↔ tên thật để ở file riêng trên máy công ty, ngoài thư mục này
- **Lesson** và **Ask first** hay được chép đi nơi khác: chỉ viết kiến thức chung, không có số ticket, tên kênh, CAN ID, version hay mốc giao hàng của dự án
- **Reuse** cũng vậy: cheat sheet hoặc lab ngoài công ty chỉ nhận kiến thức chung, không nhận config hay code của khách
- `.gitignore` chỉ cho commit các file của bộ mẫu. Vì vậy **git không giữ bản sao** của ghi chú, và `git clean -fdX` sẽ xóa hết chúng. Hãy để thư mục ở nơi công ty có backup
