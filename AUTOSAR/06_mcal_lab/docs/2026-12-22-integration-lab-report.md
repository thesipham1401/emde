# Báo cáo lab tích hợp: chạy tự động đêm 2026-12-22

Viết cho bạn đọc sáng mai. Mọi thứ nằm trên branch `feat/integration-lab`, trong worktree
`D:\Embedded\.claude\worktrees\integration-lab\AUTOSAR\06_mcal_lab`. Main tree (`D:\Embedded\AUTOSAR`) không bị đụng:
các file bạn đang sửa dở (`mcal/src/Dio.c`, `Port.c`, `aurix/*_Hw.c`, `BoardUp.c`, `spc58/Spi_Hw.c` đã xoá…) vẫn y nguyên.
`ticket_notes/` (mẫu ghi chú ticket) vẫn nằm ở main tree và chưa commit, đúng ý bạn: dữ liệu khách hàng ở lại máy công ty.

Tóm tắt: xong **I1, I2, I3 và I5**. **I4 (start-up EcuM/BswM) chưa làm**: tôi dừng có chủ ý, lý do ở mục 5. Mọi bộ test đều
xanh. Branch chưa merge vào `main`.

## 1. Đã làm xong

| Mốc | Commit | Nội dung | Bước của learner |
|---|---|---|---|
| Thiết kế | `6225e51` | `docs/2026-12-22-integration-lab-design.md`: mục tiêu, I1–I5, I1 chi tiết (§12–§14 cho I2, I3, I5) | |
| I1 | `e1210ba` `06bd1d6` `4c040bc` `a731f33` | Mini OS: basic task, FULL/NON preemption, alarm trên STM, OsIsr gate lồng nhau theo SRPN, trace; app trên OS (runnable Ctrl 5 ms, Diag 100 ms, Comms); generator Os module từ ARXML; `build.py timing`; tab **Timeline** trên dashboard (`--os`) | 19: chạy app trên OS (mỗi interrupt cần OsIsr). 20: đạt yêu cầu timing §5 (deadline, không mất activation, load ≤ 60 % mỗi cửa sổ 10 ms) |
| I2 | `991b6e4` | Resource với priority ceiling (task và ISR), RES_SCHEDULER, 6 hàm khoá interrupt, E_OS_DISABLEDINT, đo thời gian giữ khoá; **race detector** (`os/Os_Race.c`); module **Rte** với exclusive area (`RteExclusiveAreaImplMechanism`); ISR Gpt 10 ms ghi `Sample`; Timeline có vạch khoá và dấu ◆ race | 21: bảo vệ `DiagData` và `Sample`; khoá interrupt ≤ 20 µs, resource ≤ 200 µs |
| I3 | `91188bf` | ISR **category 1/2**: cat1 không bị SuspendOS hay resource chặn; cat1 gọi service OS thì bị E_OS_CALLEVEL; generator bắt cat1 phải cao hơn mọi cat2 và counter, và không được dùng resource. **Latency worst-case** của ISR = lock dài nhất che nó + mỗi ISR ưu tiên cao hơn một lần. **Mô hình stack**: stack riêng mỗi task (`OsTaskLabStackSize`), một interrupt stack chung (`OsOS/OsLabIsrStackSize`, ISR lồng nhau cộng dồn), watermark; tràn stack → `ProtectionHook(E_OS_STACKFAULT)` → kết thúc task, hoặc ShutdownOS nếu tràn trong ISR. Timeline có cột cat và bảng Stacks | 22: `IsrSpiDmaRx` phải chạy trong 5 µs, nên phải là cat1 ở SRPN 60 (sửa cả `SpiLabIrqPriority` trong module Spi); mỗi stack chừa ≥ 20 %, tổng ≤ 2048 B |
| I5 | `34bd383` | 7 kịch bản lỗi tích hợp (15–21) trên app chạy OS, dùng lại khung M4 `tools/scenario.py`. `scenario.py N` in timing report của lần chạy; `dashboard --scenario N` mở tab Timeline. Latency ISR giờ tính theo SRPN thật; report ghi `60!10` (cấu hình!thật) | Debug: từ triệu chứng tìm ra tham số sai (`--hint`, `--answer`, `--give-up`) |

I5 làm trước I4 vì nó chỉ cần I1–I3 và dùng lại khung M4. Các kịch bản I5:

| # | Triệu chứng (khách báo) | Lỗi cài | Bước bị fail |
|---|---|---|---|
| 15 | vòng điều khiển trễ mỗi 100 ms | `Task_100ms/OsTaskPriority` 40 | 20 |
| 16 | như trên, nhưng priority đúng | `Task_100ms/OsTaskSchedule` NON | 20 |
| 17 | sample cảm biến nửa cũ nửa mới, bench không tái hiện được | `EA_Sample` COOPERATIVE | 21 |
| 18 | mọi interrupt thỉnh thoảng trễ 80 µs | `EA_DiagData` ALL_INTERRUPT_BLOCKING | 21 |
| 19 | record chẩn đoán không bao giờ được ghi | `Task_100ms/OsTaskLabStackSize` 512 | 19 |
| 20 | OS cảnh báo về interrupt DMA sau khi update MCAL | `SpiDriver/SpiLabIrqPriority` 10 | 22 |
| 21 | sample cảm biến đứng yên | `IsrGpt10ms/OsIsrLabSource` STM0_SR1 | 19 |

## 2. Kết quả test (chạy lại sau commit cuối)

| Bộ test | Kết quả |
|---|---|
| `python tools/build.py test --flavor aurix --ref` | 1001/1001 (gồm Os kernel 51/51, OsGen 37, Timing 28, Scenarios 15, bước 19–22 PASS) |
| `python tools/build.py test --flavor spc58 --ref` | 700/700 |
| `python -m unittest tests.test_os_steps` | 13/13 OK (reference + 12 cấu hình sai của bước 19–22) |
| `python -m unittest tests.test_scenario_runs` | OK: build và chạy cả 21 kịch bản; mỗi kịch bản OS hiện triệu chứng và làm fail đúng bước của nó; bản build sạch không có triệu chứng nào |
| `node tests/test_dashboard.mjs` / `--flavor spc58` | 75/75, 46/46 |
| `node tests/test_spi_view.mjs`, `test_timeline_view.mjs` | 42/42, 62/62 |

Số của reference (chạy 2 s):

- Mọi runnable PASS: Ctrl 400 µs, Diag 4.4 ms; load max 48.6 %; không có race.
- `Res_DiagData` giữ tối đa 80 µs, `OSInterrupts` 8 µs.
- `IsrSpiDmaRx` là cat1, prio 60, latency 0.
- Stack (peak/size): 336/424, 400/504, 544/680; interrupt stack 240 (lồng nhau)/304; tổng 1912/2048 B.
- Không có lỗi OS.

Tôi đã chụp màn hình (headless Edge) tab Timeline của reference và của kịch bản 18 để xác nhận bảng Stacks, cột cat, banner
kịch bản và dòng AllInterrupts đỏ đều hiển thị đúng.

## 3. Cách tự kiểm tra (10 phút)

```bash
cd D:/Embedded/.claude/worktrees/integration-lab/AUTOSAR/06_mcal_lab
python tools/build.py timing --ref          # báo cáo: tasks, ISRs (cat, latency), runnables, locks, shared data, stacks: tất cả PASS
node tools/dashboard.mjs --os --ref         # tab Timeline: task, ISR, vạch khoá cam/hồng, bảng Stacks
python -m unittest tests.test_os_steps      # bước 19–22 trên cấu hình đúng và sai
python tools/scenario.py 15                 # một kịch bản I5: đọc triệu chứng và report, rồi --hint / --answer <tham số>
node tools/dashboard.mjs --scenario 18      # xem một kịch bản trên tab Timeline
```

Các câu trả lời sai điển hình mà bài muốn bạn gặp (đều có test trong `test_os_steps.py`):

- I2:
  - Không có exclusive area → `DiagData: 10 unprotected access(es)`, kèm câu `Task_100ms writes DiagData while Task_5ms,
    which reads it, could preempt it`.
  - Khoá interrupt cho DiagData → `AllInterrupts was held up to 80.0 us, the budget of an interrupt lock is 20 us`.
- I3:
  - Để DMA là CATEGORY_2 → `IsrSpiDmaRx can start up to 8.0 us after its request (OSInterrupts held 8.0 us), the
    requirement is 5 us`.
  - Cat1 nhưng prio 10 → generator báo phải cao hơn counter (50).
  - EA_Sample dùng ALL_INTERRUPT_BLOCKING → ISR cat1 cũng bị chặn 8 µs.
  - Để stack mặc định → `the stacks take 4096 bytes of RAM, the budget is 2048`.
  - Task_100ms chỉ có 512 B → stack fault mỗi job.
  - Interrupt stack chỉ đủ cho một ISR → `must hold every ISR nested: 240 bytes`.

## 4. Chỗ lab đơn giản hoá so với AUTOSAR thật (đã ghi trong design và trong header Os.h)

- `RteExclusiveAreaImplementation` để phẳng trong module Rte (AUTOSAR lồng nó trong `RteSwComponentInstance`).
- Gọi `EnableAllInterrupts`/`ResumeX` sai cặp bị báo E_OS_NOFUNC (AUTOSAR không báo, chỉ là undefined).
- Race detector "tĩnh theo những gì đã thấy": chỉ tính những context đã truy cập dữ liệu trong lần chạy này.
- ISR cat1 vẫn được lab ghi lại cho Timeline (OS thật không thấy chúng); gọi service OS từ cat1 bị từ chối (AUTOSAR: undefined).
- Stack là số byte khai báo (`Os_Lab_StackPush/Pop`), không đo bộ nhớ thật.
- ProtectionHook luôn được gọi (AUTOSAR: chỉ khi cấu hình `OsProtectionHook`).
- ISR tràn stack thì ShutdownOS, vì lab không cắt ngang được một ISR.
- Task hay ISR kết thúc mà còn giữ resource hay khoá: OS nhả hộ và báo lỗi (E_OS_RESOURCE / E_OS_DISABLEDINT).
- Kịch bản OS không có register snapshot hay checker (đó là công cụ của phần MCAL); công cụ của chúng là timing report và
  Timeline.

## 5. Chưa làm: I4 (start-up), cần bạn chọn

Tôi dừng có chủ ý trước I4. Nó thêm hai module mới (EcuM, BswM), và có một lựa chọn thiết kế nên để bạn quyết. Đề xuất của
tôi:

- **EcuM rút gọn**:
  - `EcuMDriverInitListZero/One` sinh từ cấu hình (mỗi mục: module, init function, config), chạy trước StartOS.
  - `EcuM_StartupTwo` chạy sau StartOS, trong một init task; Comms_Init chuyển vào đây.
  - Thay phần init viết tay trong `app/os/main_os.c`.
- **Bước 23 của learner**: sắp thứ tự init (Mcu → clock → PLL → Port → Gpt → Spi → BoardUp). Check sẽ bắt các lỗi thứ tự như
  "Port_Init trước Mcu_InitClock", "dùng Spi trước Spi_Init", "gọi service OS trước StartOS".
- **Thêm kịch bản I5** sau đó: init sai thứ tự; ISR quá dài; mất activation vì `OsTaskActivation` 1.

**Câu hỏi cho bạn**: BswM nên ở mức "rule + action list" (gần thật hơn, nhiều cấu hình hơn), hay chỉ cần EcuM init list
(gọn, tôi recommend làm cái này trước)?

Branch `feat/integration-lab` chưa merge vào `main`. Khi bạn xem xong thì tự merge, hoặc bảo tôi làm.
