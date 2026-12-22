# DetLog: giữ lỗi DET qua reset

Khi ECU của khách reset, log DET trong RAM thường mất theo. `DetLog` ghi lỗi vào vùng RAM mà start-up code không xóa, nên sau reset vẫn đọc được: lỗi gì, lần đầu và lần cuối lúc nào, bao nhiêu lần, ở lần boot nào, và ECU reset vì sao.

**Tình trạng:** đã test trên virtual MCU của lab. Cấu hình cho AURIX (`det/target/DetLog_Cfg.h`) mới chỉ được biên dịch thử với header giả lập, **chưa chạy trên phần cứng thật**.

## Kết quả trông thế nào

Watchdog reset ECU liên tục, và ứng dụng gọi sai DIO mỗi 10 ms (chạy bằng `python tests/test_detlog_run.py`):

```
DET log: boot 4, 4 different errors

Boots
     1  build 0x00010000  reset: 0x00010000  PORST
     2  build 0x00010000  reset: 0x00000001  ESR0
     ...
Errors, oldest first (time since the start of that boot)
  #  boot    first     last  count  kind  module  function         error
  1     1  0.010 s  0.590 s     59  dev   Dio     Dio_ReadChannel  DIO_E_PARAM_INVALID_CHANNEL_ID
  2     2  0.010 s  0.590 s     59  dev   Dio     Dio_ReadChannel  DIO_E_PARAM_INVALID_CHANNEL_ID
```

## Cách hoạt động

- **Lỗi lặp lại chỉ chiếm một dòng** trong mỗi lần boot, kèm số lần. Lỗi báo mỗi chu kỳ không đẩy lỗi khác ra ngoài.
- **4 lỗi đầu tiên không bao giờ bị ghi đè** cho tới khi gọi `DetLog_Clear`. Lỗi đầu tiên thường gần nguyên nhân nhất.
- **Không tin dữ liệu nào chưa kiểm tra.** Sau khi bật nguồn, RAM chứa giá trị ngẫu nhiên; reset cũng có thể cắt ngang lúc đang ghi. Mỗi dòng có mã kiểm tra riêng, hỏng dòng nào thì chỉ mất dòng đó.
- RAM cần 660 byte với cấu hình mặc định (16 lỗi, 8 lần boot).

## Gắn vào project

1. Chép `det/DetLog.c`, `det/DetLog.h` và `det/target/DetLog_Cfg.h`. Các file `DetLog_Lab.*` và `det/DetLog_Cfg.h` chỉ dùng cho lab.
2. Sửa `DetLog_Cfg.h`, xem từng dòng có chữ `CHECK`.
3. Trong cấu hình Det, container `DetNotification`:
   - `DetErrorHook` = `DetLog_ErrorHook`
   - `DetReportRuntimeErrorCallout` = `DetLog_RuntimeErrorHook`
   - header khai báo: `DetLog.h`

   Không phải sửa code của DET.
4. Gọi `DetLog_Init(<reset status>)` sớm nhất có thể, với giá trị thô của `SCU_RSTSTAT` (`MODULE_SCU.RSTSTAT.U`). Phải đọc **trước khi** có code nào xóa thanh ghi này. Lỗi báo trước `DetLog_Init` vẫn được giữ.
5. Đặt `DetLog_Ram` vào section không bị xóa.

### Kiểm tra trước khi tin nó

Đây là những chỗ khiến log trống mà không ai biết vì sao:

| Kiểm tra | Cách làm |
|---|---|
| Section không bị start-up code xóa | Tìm `DetLog_Ram` trong file `.map`, so với bảng clear/copy |
| Phần cứng không xóa RAM khi warm reset | Trường `RAMIN` và `RAMINSEL` trong `DMU_HF_PROCONRAM`. Ý nghĩa từng giá trị xem User Manual. **Chỉ đọc, đừng sửa UCB**: ghi sai có thể khóa chip |
| Bootloader không dùng chung vùng RAM này | Hỏi người giữ bootloader, so hai file `.map` |
| Bộ nhớ không qua cache | Dữ liệu còn trong cache lúc reset thì mất |
| Nhiều core | Khóa ngắt chỉ khóa core đang chạy. Mỗi core một log, hoặc thêm spinlock |
| Thời gian khóa ngắt | Mỗi lần báo lỗi duyệt cả 16 dòng. Chưa đo trên chip thật, hãy đo nếu project có giới hạn |

**Phép thử bắt buộc:** cố ý gọi một API sai, gây software reset, rồi đọc log. Thấy lỗi đó với số boot nhỏ hơn hiện tại thì mới dùng được. Sau đó tắt nguồn và bật lại: log phải trống.

## Lấy log từ ECU của khách

Dặn khách **đừng tắt nguồn**. Reset thì được, mất nguồn là mất log.

Trace32, dùng `Attach` vì `Up` sẽ reset chip:

```
SYStem.Mode Attach
Break
Data.SAVE.Binary detlog.bin Var.RANGE(DetLog_Ram)
```

Debugger khác: lưu vùng nhớ của `DetLog_Ram` ra file nhị phân. Lưu cả vùng RAM lớn hơn cũng được, công cụ tự tìm log bên trong.

Rồi đọc trên máy bạn:

```
python tools/detlog.py detlog.bin --elf-build 0x00010203
```

- `--elf-build` cảnh báo khi log thuộc build khác với ELF bạn đang có.
- Module riêng của project: thêm tên vào một file CSV cùng định dạng với `tools/detlog_names.csv`, rồi dùng `--names`.
- Mang sang máy khác chỉ cần `detlog.py` và `detlog_names.csv`.

Không cắm được debugger thì đọc bằng `DetLog_Get` và `DetLog_GetBoot` qua một dịch vụ chẩn đoán. Đọc xong thì gọi `DetLog_Clear`, để 4 dòng đầu dành cho lỗi tiếp theo.

## Đọc kết quả

| Thấy | Nghĩa là |
|---|---|
| Lỗi có `last` sát lúc reset | Nghi ngờ đầu tiên, nhưng chưa phải bằng chứng |
| Lỗi có `count` rất lớn | Lỗi trong hàm chạy theo chu kỳ. Xem lỗi có `first` sớm hơn trước |
| Reset lặp lại mà không có lỗi DET | Nguyên nhân không đi qua DET: watchdog, trap, nguồn |
| `reset: not recorded` | `DetLog_Init` không chạy tới trong lần boot đó |
| Có `PORST` và boot bắt đầu lại từ 1 | Mất nguồn, log cũ đã mất |
| `overwritten` | Có lỗi ở giữa đã bị ghi đè |
| `count` thiếu 1 | Reset cắt ngang lúc đang đếm |

`DetLog` chỉ ghi được những gì DET báo. Project tắt `DevErrorDetect` thì chỉ còn runtime error.
