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
| I3 | `91188bf` | ISR **category 1/2** (cat1 không bị SuspendOS/resource chặn, gọi service OS thì E_OS_CALLEVEL; generator bắt cat1 phải cao hơn mọi cat2 và counter, không được dùng resource); **latency worst-case** của ISR (lock dài nhất che nó + mỗi ISR ưu tiên cao hơn một lần); **mô hình stack**: stack riêng mỗi task (`OsTaskLabStackSize`), một interrupt stack chung (`OsOS/OsLabIsrStackSize`, ISR lồng nhau cộng dồn), watermark, tràn stack → `ProtectionHook(E_OS_STACKFAULT)` → kết thúc task hoặc ShutdownOS; Timeline có cột cat và bảng Stacks | 22: `IsrSpiDmaRx` phải chạy trong 5 µs → phải là cat1 ở SRPN 60 (sửa cả `SpiLabIrqPriority` trong module Spi); stack chừa ≥ 20 %, tổng ≤ 2048 B |

Chi tiết I2: §12, I3: §13 của file design. README có hàng bước 21, 22 và mục "Shared data", "ISRs and stacks".

## 2. Kết quả test (chạy lại sau commit cuối)

| Bộ test | Kết quả |
|---|---|
| `python tools/build.py test --flavor aurix --ref` | 998/998 (gồm Os kernel 51/51, OsGen 37, Timing 27, bước 19–22 PASS) |
| `python tools/build.py test --flavor spc58 --ref` | 697/697 |
| `python -m unittest tests.test_os_steps` | 13/13 OK (reference + 12 cấu hình sai của bước 19–22) |
| `node tests/test_dashboard.mjs` / `--flavor spc58` | 75/75, 46/46 |
| `node tests/test_spi_view.mjs`, `test_timeline_view.mjs` | 42/42, 62/62 |

Số của reference (2 s): mọi runnable PASS, Ctrl 400 µs, Diag 4.4 ms, load max 48.6 %; không race; `Res_DiagData`
giữ tối đa 80 µs, `OSInterrupts` 8 µs; ISR Gpt 10 ms chạy 199 lần, mỗi lần 8 µs; `IsrSpiDmaRx` cat1 prio 60, latency 0;
stack 336/424, 400/504, 544/680, interrupt stack 240 (lồng nhau)/304, tổng 1912/2048 B; không lỗi OS. Đã chụp màn hình tab
Timeline (headless Edge) để xác nhận bảng Stacks và cột cat hiển thị đúng.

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

I3, các câu sai điển hình (đều có test trong `test_os_steps.py`): để DMA là CATEGORY_2 → `IsrSpiDmaRx can start up to
8.0 us after its request (OSInterrupts held 8.0 us), the requirement is 5 us`; cat1 nhưng prio 10 → generator báo phải cao hơn
counter (50); EA_Sample dùng ALL_INTERRUPT_BLOCKING → cat1 cũng bị chặn 8 µs; để stack mặc định → `the stacks take 4096 bytes of
RAM, the budget is 2048`; Task_100ms 512 B → stack fault mỗi job, Diag không bao giờ chạy xong; interrupt stack chỉ đủ cho một ISR
→ `must hold every ISR nested: 240 bytes`.

## 4. Chỗ lab đơn giản hoá so với AUTOSAR thật (đã ghi trong design và header Os.h)

- `RteExclusiveAreaImplementation` để phẳng trong module Rte (AUTOSAR lồng nó trong `RteSwComponentInstance`).
- Đến I2 mọi ISR là category 2, nên `SuspendOSInterrupts` khoá hết; khi có category 1 (I3) thì mới khác `SuspendAll`.
- Gọi `EnableAllInterrupts`/`ResumeX` sai cặp bị báo lỗi E_OS_NOFUNC (OS thật thường không báo, chỉ là undefined).
- Race detector là "tĩnh theo những gì đã thấy": chỉ biết những context đã truy cập dữ liệu trong lần chạy này; một
  accessor chưa từng chạy thì chưa được tính.
- I3: ISR cat1 vẫn được lab ghi lại cho Timeline (OS thật không thấy chúng); gọi service OS từ cat1 bị từ chối (AUTOSAR:
  undefined). Stack là số byte khai báo (`Os_Lab_StackPush/Pop`), không đo bộ nhớ thật; ProtectionHook luôn được gọi (AUTOSAR:
  chỉ khi cấu hình `OsProtectionHook`); ISR tràn stack thì ShutdownOS vì lab không cắt ngang được ISR.
- Một task hay ISR kết thúc mà còn giữ resource/khoá: OS nhả hộ và báo lỗi (E_OS_RESOURCE / E_OS_DISABLEDINT), giống
  hành vi của OS có ProtectionHook mức tối thiểu.

## 5. Chưa làm / bước tiếp

Kế hoạch còn lại theo design §2:

- **I4**: start-up: EcuM (init list từ cấu hình), StartOS, BswM rút gọn. Bước learner: sắp thứ tự start-up.
- **I5**: kịch bản lỗi cài sẵn cho phần tích hợp (dùng lại khung M4 `tools/scenario.py`): race, ISR quá dài, stack overflow,
  thiếu OsIsr, khoá interrupt quá lâu…

Không có gì cần bạn quyết gấp. Branch chưa merge vào `main`; khi bạn xem xong thì merge hoặc bảo tôi làm.
