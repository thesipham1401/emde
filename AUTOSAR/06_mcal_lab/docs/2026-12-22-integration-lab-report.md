# Báo cáo lab tích hợp: chạy tự động 2026-12-22 (cập nhật: I6 BswM rút gọn xong)

Viết cho bạn đọc sáng mai. Mọi thứ nằm trên branch `feat/integration-lab`, trong worktree
`D:\Embedded\.claude\worktrees\integration-lab\AUTOSAR\06_mcal_lab`. Main tree (`D:\Embedded\AUTOSAR`) không bị đụng:
các file bạn đang sửa dở (`mcal/src/Dio.c`, `Port.c`, `aurix/*_Hw.c`, `BoardUp.c`, `spc58/Spi_Hw.c` đã xoá…) vẫn y nguyên.
`ticket_notes/` (mẫu ghi chú ticket) vẫn nằm ở main tree và chưa commit, đúng ý bạn: dữ liệu khách hàng ở lại máy công ty.

Tóm tắt: xong **I1 đến I6**. I4 làm theo lựa chọn của bạn: **chỉ EcuM** (mục 5). I6 là **BswM rút gọn** theo yêu cầu "làm tiếp
BswM rút gọn đi" (mục 6): KL15, post-run, shutdown, ngủ và thức qua CAN. Mọi bộ test đều xanh.
Branch chưa merge vào `main`.

## 1. Đã làm xong

| Mốc | Commit | Nội dung | Bước của learner |
|---|---|---|---|
| Thiết kế | `6225e51` | `docs/2026-12-22-integration-lab-design.md`: mục tiêu, I1–I5, I1 chi tiết (§12–§14 cho I2, I3, I5) | |
| I1 | `e1210ba` `06bd1d6` `4c040bc` `a731f33` | Mini OS: basic task, FULL/NON preemption, alarm trên STM, OsIsr gate lồng nhau theo SRPN, trace; app trên OS (runnable Ctrl 5 ms, Diag 100 ms, Comms); generator Os module từ ARXML; `build.py timing`; tab **Timeline** trên dashboard (`--os`) | 19: chạy app trên OS (mỗi interrupt cần OsIsr). 20: đạt yêu cầu timing §5 (deadline, không mất activation, load ≤ 60 % mỗi cửa sổ 10 ms) |
| I2 | `991b6e4` | Resource với priority ceiling (task và ISR), RES_SCHEDULER, 6 hàm khoá interrupt, E_OS_DISABLEDINT, đo thời gian giữ khoá; **race detector** (`os/Os_Race.c`); module **Rte** với exclusive area (`RteExclusiveAreaImplMechanism`); ISR Gpt 10 ms ghi `Sample`; Timeline có vạch khoá và dấu ◆ race | 21: bảo vệ `DiagData` và `Sample`; khoá interrupt ≤ 20 µs, resource ≤ 200 µs |
| I3 | `91188bf` | ISR **category 1/2**: cat1 không bị SuspendOS hay resource chặn; cat1 gọi service OS thì bị E_OS_CALLEVEL; generator bắt cat1 phải cao hơn mọi cat2 và counter, và không được dùng resource. **Latency worst-case** của ISR = lock dài nhất che nó + mỗi ISR ưu tiên cao hơn một lần. **Mô hình stack**: stack riêng mỗi task (`OsTaskLabStackSize`), một interrupt stack chung (`OsOS/OsLabIsrStackSize`, ISR lồng nhau cộng dồn), watermark; tràn stack → `ProtectionHook(E_OS_STACKFAULT)` → kết thúc task, hoặc ShutdownOS nếu tràn trong ISR. Timeline có cột cat và bảng Stacks | 22: `IsrSpiDmaRx` phải chạy trong 5 µs, nên phải là cat1 ở SRPN 60 (sửa cả `SpiLabIrqPriority` trong module Spi); mỗi stack chừa ≥ 20 %, tổng ≤ 2048 B |
| I4 | `2097688` | Start-up bằng **EcuM** (mục 5): init list ListZero/ListOne trước StartOS, ListTwo (lab) sau StartOS trong một autostart task; `OsTaskAutostart`; module EcuM trong ARXML và generator; Requirements §6; bảng Start-up trong timing report và tab Timeline; kịch bản 22–24 | 23: sắp thứ tự init |
| I6 | `I6_COMMIT` | **BswM rút gọn** (mục 6): mode request port, condition, expression, rule, action list TRIGGER/CONDITION, callout, timer, GoDown; `EcuM_GoDownHaltPoll` (ShutdownOS rồi TCAN2451 cắt VCC1); đầu vào KL15; Requirements §7 Modes; `build.py modes`; log Modes trên tab Timeline; kịch bản 25–27 | 24: cấu hình module BswM để ECU ngủ và thức đúng §7 |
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
| 22 | chip SPI im lặng sau khi "dọn" cấu hình EcuM (I4) | `Port.Init` và `Comms.Init` đổi chỗ | 23 |
| 23 | Det báo `MCU_E_PLL_NOT_LOCKED` mỗi lần khởi động (I4) | `DistributePllClock` chạy trước `WaitPllLocked` | 23 |
| 24 | sample không bao giờ đổi, interrupt Gpt không đến (I4) | `Task_Init` không gọi `EcuM_StartupTwo` | 23 |
| 25 | tắt khoá điện thì OS dừng nhưng ECU vẫn có điện, hao ắc quy (I6) | `C_CommsStopped` so với 0 (RUNNING) thay vì 1 | 24 |
| 26 | tắt khoá điện, ECU không bao giờ ngủ, không có cảnh báo (I6) | `AL_PostRun` là `BSWM_CONDITION` | 24 |
| 27 | post-run bắt đầu mà không bao giờ kết thúc (I6) | `Task_10ms` không gọi `BswM_MainFunction` | 24 |

## 2. Kết quả test (chạy lại sau commit cuối)

| Bộ test | Kết quả |
|---|---|
| `python tools/build.py test --flavor aurix --ref` | 1066/1066 (gồm Os kernel 53/53, **Bswm 12/12**, OsGen 56, Timing 41, **Modes 15**, Scenarios 15, Datasheet 58, bước 19–24 PASS) |
| `python tools/build.py test --flavor spc58 --ref` | 749/749 |
| `python -m unittest tests.test_os_steps` | 19/19 OK (reference qua cả 6 bước + các cấu hình sai của bước 19–24) |
| `python -m unittest tests.test_scenario_runs` | OK: build và chạy cả 27 kịch bản; mỗi kịch bản OS hiện triệu chứng và làm fail đúng bước của nó (22–24: bước 23; 25–27: bước 24); bản build sạch không có triệu chứng nào |
| `node tests/test_dashboard.mjs` / `--flavor spc58` | 79/79, 50/50 |
| `node tests/test_spi_view.mjs`, `test_timeline_view.mjs` | 42/42, 71/71 |

Số của reference (chạy 2 s):

- Mọi runnable PASS: Ctrl 400 µs, Diag 4.4 ms; load max 48.6 %; không có race.
- `Res_DiagData` giữ tối đa 80 µs, `OSInterrupts` 8 µs.
- `IsrSpiDmaRx` là cat1, prio 60, latency 0.
- Stack (peak/size): 336/424, 400/504, 544/680, `Task_Init` 96/128; interrupt stack 240 (lồng nhau)/304; tổng 2040/2048 B.
- Start-up: ListOne xong và StartOS ở 429 µs (riêng `Comms.Init` mất 379 µs vì BoardUp), `Rte.Start` chạy ngay sau đó
  trong `Task_Init`. Thứ tự PASS.
- Không có lỗi OS.
- Modes (bước 24, chạy 2.5 s theo kịch bản): ngủ ở 1132.5 ms và 1914.5 ms, thức lại sau CAN wake-up, 0 warning. Thêm
  `BswM_MainFunction` vào `Task_10ms` không đổi số nào ở trên (load vẫn 48.6 %, stack vẫn 2040 B).

Tôi đã chụp màn hình (headless Edge) tab Timeline của reference, của kịch bản 18 (bảng Stacks, cột cat, banner, dòng
AllInterrupts đỏ) và của kịch bản 22 (bảng Start-up: `Comms.Init` đỏ E_NOT_OK, dòng StartOS nằm giữa ListOne và ListTwo).

## 3. Cách tự kiểm tra (10 phút)

```bash
cd D:/Embedded/.claude/worktrees/integration-lab/AUTOSAR/06_mcal_lab
python tools/build.py timing --ref          # báo cáo: tasks, ISRs (cat, latency), runnables, locks, shared data, stacks: tất cả PASS
node tools/dashboard.mjs --os --ref         # tab Timeline: task, ISR, vạch khoá cam/hồng, bảng Stacks
python -m unittest tests.test_os_steps      # bước 19–23 trên cấu hình đúng và sai
python tools/scenario.py 15                 # một kịch bản I5: đọc triệu chứng và report, rồi --hint / --answer <tham số>
node tools/dashboard.mjs --scenario 18      # xem một kịch bản trên tab Timeline
python tools/scenario.py 22                 # kịch bản start-up: bảng Start-up cho thấy thứ tự, không nói lý do
python tools/build.py modes --ref           # I6: KL15, post-run, ngủ và thức theo §7
python tools/scenario.py 25                 # kịch bản I6: ECU zombie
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
- I4:
  - Không có module EcuM → app vẫn chạy theo thứ tự mặc định (bước 19–22 qua), bước 23 báo `no EcuM module`.
  - `Port.Init` sau `Comms.Init` → `Comms.Init ran before Port.Init: it drives the chips' RST and SYNC lines…` và
    `Comms.Init returned E_NOT_OK` (BoardUp không ai trả lời).
  - Không có autostart task → `Rte.Start never ran: it is in EcuMLabDriverInitListTwo, which EcuM_StartupTwo runs…`.
    Bước 19–22 vẫn qua: chỉ bước 23 thấy lỗi này, giống ngoài đời (vòng điều khiển chạy đúng giờ trên dữ liệu cũ).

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
- I4: `EcuMLabDriverInitListTwo` là container của lab, thay cho việc BswM start RTE sau StartOS (BswM của I6 chỉ lo mode,
  không lo start-up). Một application mode, không có wake-up validation hay chọn post-build config. `Mcu.WaitPllLocked` và
  `Rte.Start` là "init function" của lab (trong AUTOSAR, chờ PLL nằm trong callout của EcuM, còn RTE do BswM start).

## 5. I4: start-up bằng EcuM (làm theo câu trả lời "bắt đầu ở EcuM cũng được")

**Cái gì mới.**

- `ecum/EcuM.h|c` (được cho sẵn, như OS): `EcuM_Init` chạy ListZero, rồi ListOne, rồi `StartOS`; `EcuM_StartupTwo` chạy
  `EcuMLabDriverInitListTwo` một lần, được gọi từ một task. Mỗi init function phát một event `ecum` (list, thời điểm, thời
  gian chạy, E_OK hay không).
- `app/os/main_os.c` không còn init bằng tay: chỉ reset, `Runnables_Declare`, rồi `EcuM_Init`.
- OS có thêm `OsTaskAutostart`: StartOS tự activate task đó trước tick đầu tiên.
- Generator đọc module **EcuM**: mỗi `EcuMDriverInitItem` có `EcuMModuleID` và `EcuMModuleService` (vd `Port` + `Init`),
  `EcuMModuleParameter` thì tuỳ chọn. Generator chỉ bắt lỗi cú pháp: hàm lạ, hàm xuất hiện hai lần, sai parameter,
  `POSTBUILD_PTR` trong ListZero. Không có module EcuM thì nó sinh thứ tự cũ (trước I4), nên bước 19–22 vẫn chạy.
- Reference: `Task_Init` (prio 40, autostart, 128 B stack) gọi `EcuM_StartupTwo`. ListZero: `Det.Init`. ListOne: Mcu ×4,
  Port, Gpt, Spi, DoorLock, Comms. ListTwo: `Rte.Start` (bật kênh Gpt 10 ms lấy mẫu).

**Bước 23** kiểm tra thứ tự thực sự đã chạy (từ event, không phải từ cấu hình) theo bảng §6 trên trang Requirements:

- Det chạy đầu tiên.
- Mcu: Init → InitClock → WaitPllLocked → DistributePllClock.
- Port sau Mcu.Init; Gpt sau khi phân phối PLL; Spi sau Port và PLL; DoorLock sau Port; Comms sau Spi và Port.
- Mọi driver phải chạy trước StartOS; `Rte.Start` chạy sau StartOS.
- Mỗi hàm chạy đúng một lần, không hàm nào trả E_NOT_OK.

Mỗi lỗi kèm lý do bằng chữ, ví dụ `DistributePllClock ran before WaitPllLocked: switching to a PLL that has not locked
fails (MCU_E_PLL_NOT_LOCKED)`.

**Khác với đề xuất hôm trước:** `Comms_Init` ở lại ListOne, không chuyển vào StartupTwo. Lý do: `RE_Comms_10ms` dùng nó ngay
ở job đầu tiên, mà driver thì phải sẵn sàng trước khi task chạy. Chỉ phần start RTE (kênh Gpt lấy mẫu) nằm sau StartOS.

**Thứ tự sai gây ra gì trong lab** (tôi đã thử từng trường hợp):

| Thứ tự sai | Triệu chứng khi chạy |
|---|---|
| Port sau Comms | BoardUp không ai trả lời, Comms E_NOT_OK, không có traffic SPI |
| Distribute trước WaitPllLocked | Det `MCU_E_PLL_NOT_LOCKED`, MCU ở lại trên oscillator |
| Không có init task | kênh Gpt 10 ms không bao giờ start (chỉ bước 23 thấy) |
| Gpt hoặc Spi trước PLL, DoorLock trước Port, Rte.Start trước StartOS | virtual MCU không có triệu chứng; bước 23 nêu quy tắc bị vi phạm |

**Hiển thị.**

- Timing report có bảng Start-up: các hàm theo thứ tự đã chạy, dòng StartOS nằm giữa hai list, kèm verdict.
- `scenario.py` ẩn phần lý do, để không lộ đáp án.
- Tab Timeline có bảng Start-up; trang mở muộn vẫn nhận được bảng này nhờ `ecumHistory`.

## 6. I6: BswM rút gọn (làm theo "làm tiếp BswM rút gọn đi")

**BswM làm gì trong lab.** Quản lý vòng đời ECU theo KL15 (khoá điện, chân P00.8):

1. KL15 bật: ECU chạy, Comms gửi các item SPI.
2. KL15 tắt: post-run 500 ms (ECU vẫn chạy); bật lại KL15 trong lúc này thì huỷ post-run.
3. Hết post-run: dừng Comms (`Comms_Stop`), đợi Comms báo STOPPED (không còn sequence SPI nào đang chạy).
4. Comms STOPPED và KL15 vẫn tắt: `EcuM_GoDownHaltPoll` → `ShutdownOS` → TCAN2451 vào Sleep, cắt VCC1 → MCU tắt.
5. CAN wake-up: TCAN2451 bật lại VCC1, MCU boot lại; nếu KL15 vẫn tắt thì post-run tính từ lúc boot.

**Tại sao phải hai pha (bước 3 rồi 4).** `BoardUp_Sleep` gửi lệnh Sleep cho TCAN2451 bằng `Spi_SyncTransmit`. Lệnh này bị từ
chối (`SPI_E_SEQ_IN_PROCESS`) nếu Comms còn sequence async đang chạy. Khi đó TCAN không ngủ, OS thì đã dừng: ECU có điện mà
không làm gì (ECU "zombie", hao ắc quy). Đây là lỗi thật hay gặp ở khách hàng, và là kịch bản 25.

**Cái gì mới.**

- `bswm/BswM.h|c` (cho sẵn, như OS và EcuM). Phần có:
  - mode request port: `BswMGenericRequest`, `BswMEcuMIndication`, và timer port của lab (`BswMLabTimerSource`);
  - condition EQUALS / EQUALS_NOT; expression AND / OR / NAND / XOR;
  - rule có true list và false list; action list `BSWM_TRIGGER` (chỉ chạy khi kết quả rule đổi) hoặc `BSWM_CONDITION`
    (chạy mỗi lần arbitrate);
  - action: user callout (`Comms_Start`, `Comms_Stop`), timer START/STOP, `BswMEcuMGoDownHaltPoll`;
  - IMMEDIATE (arbitrate ngay khi có request) và DEFERRED (arbitrate trong `BswM_MainFunction`).
  - Port chưa có `BswMModeInitValue` thì chưa có mode cho đến request đầu tiên; rule dùng nó phải chờ. (Lúc thử, tôi thấy
    nếu coi mode mặc định là 0 thì KL15 "tắt" ngay lúc boot và ECU tắt luôn, nên làm theo kiểu AUTOSAR: undefined.)
- `EcuM_GoDownHaltPoll`: ShutdownOS(E_OK) (event `osDown`, không phải lỗi), rồi `BoardUp_Sleep`; nếu vẫn còn điện thì cảnh
  báo. Sau đó `Os_Lab_Halt` kết thúc job của task đang chạy: code sau lời gọi không chạy nữa (GoDown thật không return).
- `app/os/Modes.c`: request KL15 (requester 1, lọc 3 mẫu) trong `RE_DoorLock_10ms`, request Comms (requester 2) trong
  `RE_Comms_10ms`. Reference `Task_10ms` gọi `BswM_MainFunction` cuối cùng.
- vmcu `--at <ms> <json>`: chạy một lệnh (switch, wup…) ở thời điểm ảo cho trước. Dùng cho kịch bản của bước 24.
- Generator đọc module **BswM** và sinh `os/BswM_Cfg.c`; bắt 10 loại lỗi (tham chiếu sai, vòng lặp expression/list, callout
  lạ, mode ngoài khoảng, timer port không DEFERRED, trùng requester…).
- Cấu hình OS đổi tên input `Sense` (Port, Dio, P00.8) thành `Kl15`; board của app OS có `Kl15Switch` đóng (KL15 bật), nên
  bước 19–23 không bị ảnh hưởng. Board của bạn (`config/aurix/board.json`) không bị sửa: build OS của learner tạo một bản copy
  có thêm Kl15Switch.

**Bước 24** (`python tools/build.py modes`): chạy 2500 ms với kịch bản cố định:

| Thời điểm | Sự kiện | Reference |
|---|---|---|
| 200 ms | KL15 tắt | post-run bắt đầu ở 222.4 (lọc 20 ms) |
| 400 ms | KL15 bật lại | huỷ post-run, không ngủ |
| 600 ms | KL15 tắt hẳn | ngủ ở 1132.5 ms (532.5 ms sau khi tắt) |
| 1400 ms | CAN wake-up, KL15 vẫn tắt | boot ở 1402, ngủ lại ở 1914.5 (512.5 ms sau boot) |
| 2100 ms | KL15 bật (ECU đang ngủ) | |
| 2150 ms | CAN wake-up | boot, chạy đến hết |

§7 yêu cầu: ngủ sau ít nhất 500 ms và trong vòng 560 ms kể từ khi KL15 tắt; không ngủ khi KL15 bật; mọi GoDown phải tắt
được nguồn; wake-up boot trong 10 ms; không có warning, Det hay lỗi OS.

**Kịch bản I6:**

| # | Triệu chứng | Lỗi cài | Bài học |
|---|---|---|---|
| 25 | OS dừng ngay khi tắt khoá nhưng ECU vẫn có điện | `C_CommsStopped` so với 0 (RUNNING) | giá trị mode là thỏa thuận giữa requester và cấu hình: kiểm tra cả hai phía |
| 26 | ECU không bao giờ ngủ, không cảnh báo gì | `AL_PostRun` là CONDITION | timer bị start lại mỗi 10 ms; action có tác dụng phụ phải ở list TRIGGER |
| 27 | post-run không bao giờ hết | thiếu `BswM_MainFunction` | timer và port DEFERRED chỉ chạy trong main function |

**Hiển thị.** `build.py modes` in timeline (các dòng lặp được gộp lại, vd `A_StartPostRun (18 times…)`) và bảng "KL15 off
since / until / after ms / PASS-FAIL". Tab Timeline có log **Modes** (rule, action, KL15, VCC1, boot, CAN wake-up);
`node tools/dashboard.mjs --os --ref --modes` chạy kịch bản trên dashboard.

**Chỗ đơn giản hoá so với AUTOSAR:** không có ComM, NvM (NvM_WriteAll trước khi ngủ), các nguồn và action khác của BswM,
wake-up validation, sleep target khác OFF. Timer của BswM tính theo thời gian (nửa chu kỳ dung sai), không đếm số lần gọi
main function, để timer start ngay trước main function trong cùng job không bị hụt một chu kỳ.

**Bước tiếp theo có thể làm** (chưa làm, chờ bạn):

- NvM_WriteAll trong post-run (ghi dữ liệu trước khi ngủ) và ComM (dừng giao tiếp theo kênh thay vì callout).
- Wake-up validation của EcuM (wake-up giả trên bus thì ngủ lại).
- Kịch bản: ISR quá dài; mất activation vì `OsTaskActivation` 1.

Branch `feat/integration-lab` chưa merge vào `main`. Khi bạn xem xong thì tự merge, hoặc bảo tôi làm.
