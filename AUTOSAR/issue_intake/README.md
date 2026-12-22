# Mẫu làm việc với khách khi có lỗi

Các mail tiếng Anh để hỏi khách **đủ dữ liệu ngay lần đầu**, và để chốt lại sau mỗi buổi call. Tất cả là text thuần, dán được vào Outlook hoặc Jira.

| File | Dùng khi |
|---|---|
| `1_REQUEST.txt` | Khách vừa báo lỗi mà thiếu thông tin |
| `2_MODULES.txt` | Câu hỏi riêng cho SPI, Port/Dio, CAN/Com, OS/reset, INCA, lỗi hiếm gặp. Dán vào cuối mail chính |
| `3_FOLLOW_UP.txt` | Các mail tiếp theo: còn thiếu, gửi ảnh thay vì file, đổ lỗi cho driver, không trả lời, đã tìm ra, không tái hiện được |
| `4_CALL_NOTES.txt` | Tờ ghi chép cho riêng bạn: chuẩn bị, ghi trong lúc họp, câu tiếng Anh hay cần |
| `5_CALL_SUMMARY.txt` | Mail tóm tắt gửi sau call, bản đầy đủ và bản ngắn |
| `EXAMPLE_filled.txt` | Bản điền mẫu (giả lập) của mail 1. Gửi kèm nếu khách thấy form dài |
| `EXAMPLE_call_summary.txt` | Mail tóm tắt mẫu (giả lập) |

## Cách gửi
1. Copy `1_REQUEST.txt`, thay các chỗ `<...>`
2. **Điền sẵn những gì khách đã viết**, xóa dòng không liên quan. Đừng bắt khách trả lời lại điều họ đã nói
3. Dán thêm **một, tối đa hai** khối từ `2_MODULES.txt`. Hỏi nhiều quá thì khách không trả lời
4. Trước khi gửi, tìm `<` trong mail để chắc không còn chỗ trống
5. Có hỏi S7, P5 hoặc T7: đính kèm `tc3xx_dump.cmm` và `HOW_TO_RUN.txt` từ `../t32_dump/`. Khách không dùng Trace32 hoặc TC3xx thì xóa phần nhắc tới script

Khách đang gấp: chỉ gửi các điểm có dấu `*` (1–5).

## Khi khách trả lời, đọc theo thứ tự này
1. **Điểm 3, cái gì đã đổi.** Từ hai thứ đổi cùng lúc trở lên: nhờ khách thử đổi riêng từng thứ (mail D) trước khi mở source ra đọc
2. **Điểm 5, file cấu hình.** So với cấu hình của lần còn chạy được, chưa cần debug
3. **Điểm 7, bằng chứng có đúng lúc lỗi và đúng build không.** A2L khác build với hex, hoặc log lấy sau khi reset, thì bỏ qua
4. **Điểm 2, tần suất.** Lần nào cũng bị: thử tái hiện với cấu hình của khách. Lúc bị lúc không: nghĩ tới timing, dữ liệu dùng chung, nguồn

Khách kết luận "lỗi driver" thì ghi đó là **ý kiến của khách**, chưa phải dữ kiện.

## Buổi call
1. **Trước:** copy `4_CALL_NOTES.txt`, ghi mục tiêu và các bước kiểm tra, việc dễ và khả năng cao làm trước
2. **Trong lúc họp:** tách riêng **đã đo được** và **khách nói**. Không chắc thì hỏi "Did you measure that, or is it an assumption?"
3. **5 phút cuối:** đọc lại các dữ kiện và việc cần làm, hỏi "Is that correct?". Việc nào cũng phải có tên người và ngày
4. **Trong 30 phút sau đó:** gửi `5_CALL_SUMMARY.txt`. Chép từng khối từ tờ ghi chép sang

Đọc lại mail trước khi gửi:
- Mỗi dòng ở **FACTS** đều có người đã thấy hoặc đo. Chưa thì chuyển sang **REPORTED** hoặc **HYPOTHESIS**
- Mỗi dòng ở **RULED OUT** có tên phép thử. Không có thì chưa loại trừ được
- Không có câu nào đổ lỗi, và không hứa ngày có fix nếu chưa chắc
- Hai bên chưa đồng ý điểm nào thì ghi vào **OPEN POINTS**, đừng bỏ qua

Khi đóng ticket, các mail này là nguồn để viết ghi chú trong `../ticket_notes/`: **RULED OUT** thành các dòng "Hướng sai", và **FACTS** thành bằng chứng quyết định.

## Cập nhật mẫu
Mỗi tháng chạy `python notes.py review` trong `../ticket_notes/`. Câu nào trong **Ask first** lặp lại từ hai ticket trở lên mà mẫu chưa hỏi thì thêm vào khối module tương ứng. Mỗi khối giữ tối đa 7 câu: thêm một câu thì bỏ câu ít giúp ích nhất.

## Dữ liệu mật
Mail thật và câu trả lời của khách phải ở máy công ty, trong hệ thống ticket. `.gitignore` chỉ cho commit các file mẫu. File `.arxml`, `.elf`, `.map` và schematic gửi qua kênh công ty đã thống nhất với khách, và không đưa cho AI nếu chưa được phép.
