# Báo cáo lab tích hợp: chạy tự động đêm 2026-12-22

Viết cho bạn đọc sáng mai. Mọi thứ nằm trên branch `feat/integration-lab`, trong worktree
`D:\Embedded\.claude\worktrees\integration-lab\AUTOSAR\06_mcal_lab`. Main tree (`D:\Embedded\AUTOSAR`) không bị đụng:
các file bạn đang sửa dở (`mcal/src/Dio.c`, `Port.c`, `aurix/*_Hw.c`, `BoardUp.c`, `spc58/Spi_Hw.c` đã xoá…) vẫn y nguyên.
`ticket_notes/` (mẫu ghi chú ticket) vẫn nằm ở main tree, chưa commit, đúng ý: dữ liệu khách hàng ở lại máy công ty.

## 1. Đã làm xong

| Mốc | Commit | Nội dung | Bước của learner |
|---|---|---|---|
| Thiết kế | `6225e51` | `docs/2026-12-22-integration-lab-design.md`: mục tiêu, I1–I5, I1 chi tiết | |
| I1 | `e1210ba` `06bd1d6` `4c040bc` `a731f33` | Mini OS: basic task, FULL/NON preemption, alarm trên STM, OsIsr gate lồng nhau theo SRPN, trace; app trên OS (runnable Ctrl 5 ms / Diag 100 ms, Comms); generator Os module từ ARXML; `build.py timing`; tab **Timeline** trên dashboard (`--os`) | 19: chạy app trên OS (mỗi interrupt cần OsIsr). 20: đạt yêu cầu timing §5 (deadline, không mất activation, load ≤ 60 % mỗi cửa sổ 10 ms) |
| I2 | `991b6e4` | Resource với priority ceiling (task và ISR), RES_SCHEDULER, 6 hàm khoá interrupt, E_OS_DISABLEDINT, đo thời gian giữ khoá; `Vmcu_SetIrqMask`; **race detector** (`os/Os_Race.c`); module **Rte** với exclusive area (`RteExclusiveAreaImplMechanism`); ISR Gpt 10 ms ghi `Sample`; Timeline có vạch khoá và dấu ◆ race; báo cáo timing có bảng Locks/Shared data | 21: bảo vệ `DiagData` và `Sample`, khoá interrupt ≤ 20 µs, resource ≤ 200 µs |

Chi tiết I2: §12 của file design. README đã có hàng bước 21 và mục "Shared data".

## 2. Kết quả test (chạy lại sau commit cuối)

| Bộ test | Kết quả |
|---|---|
| `python tools/build.py test --flavor aurix --ref` | 975/975 (gồm Os kernel 45/45, OsGen 31, Timing 17, bước 19/20/21 PASS) |
| `python tools/build.py test --flavor spc58 --ref` | 681/681 |
| `python -m unittest tests.test_os_steps` | 8/8 OK (reference + cấu hình sai: không có EA, Diag NON preemptive, khoá interrupt quá dài, resource thiếu ref ISR) |
| `node tests/test_dashboard.mjs` / `--flavor spc58` | 75/75, 46/46 |
| `node tests/test_spi_view.mjs`, `test_timeline_view.mjs` | 42/42, 56/56 |

Số của reference (2 s): mọi runnable PASS, Ctrl 400 µs, Diag 4.4 ms, load max 48.6 %; không race; `Res_DiagData`
giữ tối đa 80 µs, `OSInterrupts` 8 µs; ISR Gpt 10 ms chạy 199 lần, mỗi lần 8 µs; không lỗi OS.

## 3. Cách tự kiểm tra (5 phút)

```bash
cd D:/Embedded/.claude/worktrees/integration-lab/AUTOSAR/06_mcal_lab
python tools/build.py timing --ref          # báo cáo timing + Locks + Shared data, tất cả PASS
node tools/dashboard.mjs --os --ref         # mở trang, tab Timeline: task, ISR, vạch khoá cam/hồng
python -m unittest tests.test_os_steps      # bước 19–21 trên cấu hình đúng và sai
```

Muốn thấy race: trong `tools/oscfg.py` bỏ phần `eas` của REFERENCE (hoặc tự sửa `Mcal.arxml` của bạn, bỏ
`RteExclusiveAreaImplementation`), chạy `python tools/build.py timing`: báo `DiagData: 10 unprotected access(es)`,
`first at 7.750 ms: Task_100ms writes DiagData while Task_5ms, which reads it, could preempt it`, và Timeline có ◆ đỏ.
Đổi `EA_DiagData` sang ALL_INTERRUPT_BLOCKING: hết race nhưng `AllInterrupts was held up to 80.0 us, the budget of
an interrupt lock is 20 us`. Đây là hai câu trả lời sai điển hình mà bài muốn bạn gặp.

## 4. Chỗ lab đơn giản hoá so với AUTOSAR thật (đã ghi trong design và header Os.h)

- `RteExclusiveAreaImplementation` để phẳng trong module Rte (AUTOSAR lồng nó trong `RteSwComponentInstance`).
- Đến I2 mọi ISR là category 2, nên `SuspendOSInterrupts` khoá hết; khi có category 1 (I3) thì mới khác `SuspendAll`.
- Gọi `EnableAllInterrupts`/`ResumeX` sai cặp bị báo lỗi E_OS_NOFUNC (OS thật thường không báo, chỉ là undefined).
- Race detector là "tĩnh theo những gì đã thấy": chỉ biết những context đã truy cập dữ liệu trong lần chạy này; một
  accessor chưa từng chạy thì chưa được tính.
- Một task hay ISR kết thúc mà còn giữ resource/khoá: OS nhả hộ và báo lỗi (E_OS_RESOURCE / E_OS_DISABLEDINT), giống
  hành vi của OS có ProtectionHook mức tối thiểu.

## 5. Chưa làm / bước tiếp

Xem mục 6 (cập nhật cuối đêm) để biết I3 có kịp không. Kế hoạch còn lại theo design §2:

- **I3**: ISR category 1 và 2 (cat1 không được gọi service OS, không bị SuspendOS khoá), mô hình stack cho mỗi task/ISR
  với watermark, stack overflow, ProtectionHook. Bước learner: phân loại ISR, chọn kích thước stack.
- **I4**: start-up: EcuM (init list từ cấu hình), StartOS, BswM rút gọn. Bước learner: sắp thứ tự start-up.
- **I5**: kịch bản lỗi cài sẵn cho phần tích hợp (dùng lại khung M4 `tools/scenario.py`): race, ISR quá dài, stack overflow,
  thiếu OsIsr, khoá interrupt quá lâu…

Không có gì cần bạn quyết gấp. Branch chưa merge vào `main`; khi bạn xem xong thì merge hoặc bảo tôi làm.
