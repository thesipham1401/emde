# Dump register AURIX TC3xx bằng Trace32

Khách chạy một script, gửi lại một file text. Bạn chạy một lệnh và thấy ngay cờ lỗi, cấu hình SPI/DMA, trạng thái từng pin, lý do reset. Không phải nhắn qua nhắn lại để xin từng register.

**Tình trạng: đã chạy trên Trace32 thật, chưa chạy trên chip thật.** Ngày 2026-12-22, script chạy hết trên TRACE32 TriCore Simulator bản 2023.09 với 15 loại chip từ TC333LP đến TC399XP, kể cả khi có bus error và khi không có quyền đọc. Simulator coi register ngoại vi là RAM, nên nó không cho biết chip thật phản ứng thế nào. Làm phần [Chạy thử](#chạy-thử-trước-khi-gửi-khách) trước khi gửi khách.

| File | Để làm gì |
|---|---|
| `tc3xx_dump.cmm` | Script Trace32, **gửi cho khách** |
| `HOW_TO_RUN.txt` | Hướng dẫn tiếng Anh, **gửi kèm** |
| `regdump.py` | Đọc file khách gửi về, chạy trên máy bạn. Chỉ cần Python |
| `EXAMPLE_dump.txt` | Dump giả lập để thử: SPI bị tràn receive FIFO |
| `tests/` | Test và danh sách register của từng chip |

## Đọc file khách gửi về

```
python regdump.py tc3xx_dump_1.txt
python regdump.py tc3xx_dump_1.txt --pin P02.1 P15
python regdump.py failed.txt --compare good.txt
```

Lệnh đầu in ra (trích, từ file ví dụ):

```
Look at this first
  ! QSPI2: receive FIFO overflow
  ! DMA channel 13: a request was lost (TRL)
  ! P02.1 drives 1 but reads 0: short, strong load, or another driver on the line?
...
QSPI2  master, enabled, phase wait (idle), TX FIFO 0, RX FIFO 4
  last frame  CS 3, 8 bits, MSB first, lead 100 ns, trail 80 ns, idle 80 ns
  CS 3   10.000 MBaud (clock / 20), CPOL 0 CPHA 1, active low
```

`--compare` là lệnh đáng dùng nhất khi khách nói "bản trước vẫn chạy". Nó tách riêng phần **cấu hình** khác nhau và phần **tự thay đổi khi chạy**.

Đọc cho đúng:
- **Cờ lỗi có thể là cờ cũ.** Nó giữ nguyên tới khi phần mềm xóa
- **Baud rate tính với QSPI clock 200 MHz.** Project dùng clock khác thì thêm `--fqspi <MHz>`
- **`running`**: các register không đọc cùng một lúc, nên OUT và IN lệch nhau chưa chắc là lỗi
- **D15 và A11** chỉ là TIN và địa chỉ trả về khi core dừng ngay đầu trap handler
- `SCU_RSTSTAT` bằng 0 thường là do phần mềm đã xóa lúc khởi động

## Script đọc gì

- **QSPI**: clock, trạng thái, cấu hình, ngắt, và DMA channel phục vụ nó (tự tìm qua `SRC_QSPIx`)
- **Port**: IN, OUT, IOCR, PDR, ESR, PDISC của mọi port, và PCSR của P33, P34. P40, P41 chỉ có input nên không đọc OUT, ESR
- **Reset và trap**: `SCU_RSTSTAT`, watchdog, `DSTR`/`DATR`/`DEADD`/`PSTR` của từng core, và PC, A11, D15 khi core đã dừng
- **DetLog**: nếu ELF có `DetLog_Ram` và core đã dừng thì lưu thêm file `_detlog.bin`

Hỗ trợ TC33x, 35x, 36x, 37x, 38x, 39x. Không hỗ trợ TC2xx.

Vì sao an toàn cho ECU của khách:
- Chỉ đọc, không có lệnh ghi, reset, dừng hay chạy
- Chỉ đọc register có thật trên chip đó, và kiểm tra module QSPI, DMA có clock trước. Địa chỉ lấy từ header của Infineon; riêng TC39x đã so thêm với file register của Lauterbach và bỏ những register mà hai bên không thống nhất. Đọc sai chỗ gây bus error trên ECU, có thể kích SMU
- Không đọc `RXEXIT`, vì đọc nó là lấy mất dữ liệu khỏi FIFO

## Chạy thử trước khi gửi khách

Trên board của bạn, khoảng 15 phút:

1. `SYStem.Mode Attach`, `Break`, `DO tc3xx_dump.cmm`. Script phải chạy hết, không dừng giữa chừng
2. `python regdump.py tc3xx_dump_1.txt` không báo `WARNING`
3. So 3 giá trị với cửa sổ `PER`: một `Pxx_IOCR`, một `QSPIx_ECON`, và `SCU_RSTSTAT`
4. Cho ECU chạy (`Go`), đặt `SYStem.MemAccess Denied`, chạy lại. Phải thấy "Cannot read the ECU"
5. Đặt `SYStem.MemAccess Enable`, chạy lại khi ECU đang chạy. File phải ghi `INFO state running`, và ECU không bị reset. Đây là bước **quan trọng nhất**: bản simulator miễn phí tự dừng script sau lệnh `Go`, nên trường hợp này chưa được chạy trọn vẹn

Bước nào hỏng thì ghi lại dòng lệnh và thông báo lỗi là đủ để sửa.

## Khi nào gửi cho khách

Khi hỏi các câu **S7**, **P5**, **T7** trong `../issue_intake/2_MODULES.txt`. Gửi `tc3xx_dump.cmm` và `HOW_TO_RUN.txt`. Nhiều hệ thống mail chặn file `.cmm`, khi đó nén lại hoặc gửi qua kênh công ty.

Dump thật là dữ liệu của khách: để ở máy công ty. `.gitignore` ở đây chỉ cho commit các file của bộ công cụ.

## Sửa script

```
python tests/test_t32_dump.py
```

Chạy khoảng 2 giây, không cần Trace32. Test bắt được: đọc địa chỉ không có trên chip, sót register, đọc module không có clock, thêm lệnh làm thay đổi ECU. Test **không** chứng minh được Trace32 thật chấp nhận mọi dòng lệnh. Muốn kiểm tra cú pháp mà không cần board: tải `simtc.zip` ở trang [Download Demo](https://repo.lauterbach.com/download_demo.html) của Lauterbach, rồi gõ `SYStem.CPU TC377TP`, `SYStem.Up`, `DO tc3xx_dump.cmm`.

Đổi script làm file ví dụ thay đổi thì chạy `python tests/test_t32_dump.py --write-example`.
