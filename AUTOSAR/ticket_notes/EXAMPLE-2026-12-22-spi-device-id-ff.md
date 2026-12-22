---
id: EXAMPLE      # ticket giả lập để minh họa, không phải ticket thật
opened: 2026-12-17
closed: 2026-12-22
customer: KH-00
role: support
module: [Spi]
tags: [timing, intermittent, external-device]
root_cause_type: [config]
hours: 9
wait_days: 2
status: closed
follow_up:
---

# "Device ID read returns 0xFF sometimes after flashing the new release"

## Symptom
Đọc Device ID của transceiver thỉnh thoảng được 0xFF, khoảng 1/50 lần sau reset, từ khi lên release mới.
Chỉ xảy ra ở baud 4 MHz, không gặp ở 1 MHz.

## Environment
MCAL 2.3.1, AURIX TC3xx, HW rev C, transceiver ngoài qua SPI. Trace32, logic analyzer phía khách.
Vừa thay đổi: release mới tăng baud từ 1 lên 4 MHz.

## Root cause
`SpiTimeClk2Cs` để mặc định quá ngắn. Ở 4 MHz, khoảng từ CS xuống đến xung clock đầu tiên
thấp hơn t_CSS tối thiểu trong datasheet của transceiver, nên chip bỏ qua bit đầu tiên.

## How it was found
- Bằng chứng quyết định: ảnh logic analyzer, khoảng CS→CLK là 40 ns, datasheet yêu cầu ≥ 50 ns.
- Hướng sai (5h): nghi race giữa hai job SPI, đã thêm trace vào `Spi_AsyncTransmit`.

## Ask first
- Baud đang dùng, và baud trước khi lỗi xuất hiện
- Ảnh logic analyzer có CS và CLK trên cùng màn hình

## Fix / workaround
Tăng `SpiTimeClk2Cs` lên 100 ns trong config của khách. Thêm cảnh báo vào tài liệu tích hợp.

## Lesson
Lần sau thấy lỗi SPI lúc có lúc không và chỉ ở baud cao: đo CS→CLK và so với t_CSS của chip ngoài trước khi nghi code.

## English
"Could you capture CS and CLK on the same screen at 4 MHz? I'd like to check the CS-to-clock setup time against the transceiver datasheet."

## Reuse
- [x] Cheat sheet: SPI lúc được lúc không → kiểm tra CS setup/hold
- [ ] Scenario trong lab: Clk2Cs quá ngắn
