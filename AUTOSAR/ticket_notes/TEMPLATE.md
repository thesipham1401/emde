---
id:               # số ticket
opened:           # YYYY-MM-DD
closed:           # YYYY-MM-DD, để trống khi status là open hoặc workaround
customer:         # mã, ví dụ KH-01. Việc nội bộ: internal
role:             # driver | integration | support
module: []        # [nơi phải sửa, các module liên quan khác], ví dụ [Port, Dio]
tags: []          # kiểu lỗi, ví dụ [timing, intermittent, race]
root_cause_type: []  # [thứ phải sửa để hết hẳn, yếu tố góp phần]: code | config | hw | customer-usage | spec | tool | unknown
hours:            # giờ làm việc của riêng bạn, ví dụ 7
wait_days:        # số ngày chờ người khác trả lời hoặc gửi dữ liệu, không tính máy chạy test. 0 nếu không chờ
status:           # open | workaround (chưa có fix thật) | watching (đã đóng, chờ xem có lặp lại) | closed
follow_up:        # việc còn lại, có hạn thì ghi ngày trước: 2027-03-05 kiểm tra fix trong R7
---

# <Triệu chứng trong một dòng, bằng lời của người báo lỗi, bỏ tên riêng>

## Symptom
<!-- Chỉ những gì quan sát được: ở đâu, tần suất, từ khi nào. Nguyên nhân để ở Root cause. -->

## Environment
<!-- Version SW/MCAL, HW rev, công cụ. Ghi cả những gì VỪA THAY ĐỔI trước khi lỗi xuất hiện. -->

## Root cause
<!-- 1–2 câu. Chưa biết thì ghi "Chưa biết", rồi từng nghi ngờ kèm bằng chứng ủng hộ hoặc bác bỏ. -->

## How it was found
<!-- - Bằng chứng quyết định: ...
     - Hướng sai (3h): ...   mỗi hướng một dòng. notes.py cộng số giờ này, không nhớ giờ thì ghi "Hướng sai: ..." -->

## Ask first
<!-- Câu hỏi hoặc dữ liệu mà nếu có từ ngày đầu thì đã nhanh hơn. Mỗi ý một dòng "- ". Không có thì ghi "- Không có". -->

## Fix / workaround
<!-- Đã sửa gì, ở version nào. Lỗi khác phát hiện thêm: ghi số ticket mới. -->

## Lesson
<!-- "Lần sau thấy <triệu chứng>, kiểm tra <X> trước." Mỗi bài học một dòng, thường chỉ cần một. -->

## English
<!-- Câu đã dùng, hoặc lẽ ra nên dùng, với khách. Không có thì xóa mục này. -->

## Reuse
<!-- Chỉ giữ dòng thật sự đáng làm, xóa dòng còn lại. Đánh dấu x khi đã làm xong ở nơi đích. -->
- [ ] Cheat sheet:
- [ ] Scenario trong lab:
