# Bàn giao: đọc biển số ở trạm cân

Cập nhật 26/12/2026. Để làm tiếp với Claude Code trên máy này: mở thư mục này, rồi nhắn
"đọc BAN_GIAO.md rồi làm tiếp".

## Mục tiêu

Xe dừng trên bàn cân thì phần mềm đọc biển số từ camera cố định và đưa sang phần mềm cân có sẵn.

## Đã chốt với người dùng

- Trạm đã có phần mềm cân. Chỉ biết nó có ô để gõ biển số, chưa rõ có API hay không.
- Đầu ghi là Hikvision.
- Phiếu cân cũ có thể sai hoặc thiếu biển số, nên chỉ dùng làm gợi ý.
- Làm công cụ lấy mẫu trước, đo mô hình có sẵn, chưa đủ tốt mới train.
- Train trên máy mạnh, xuất tệp `.onnx`; máy ở trạm cân chỉ chạy mô hình, có thể yếu hơn GTX 1050 Ti.

## Đã đề xuất, người dùng chưa xác nhận từng điểm

- Người trực đặt con trỏ vào ô biển số rồi nhấn F8 để điền. Không tự gõ, để tránh điền nhầm ô.
- Bản đầu dùng một camera trước, đọc biển đầu kéo. Rơ moóc chỉ có biển phía sau, cần thêm camera.
- Chạy bằng CPU, chỉ đọc khi xe đứng yên, đọc nhiều khung hình rồi lấy kết quả nhiều nhất.
- Mục tiêu: đúng trọn biển từ 95% trên ảnh ban ngày; ảnh ban đêm đo riêng.
- Chưa có tài liệu thiết kế cho phần mềm chạy ở trạm. Cần viết và chốt trước khi làm.

## Đã làm (nhánh feat/bien-so)

| Thư mục | Việc | Đã thử đến đâu |
|---|---|---|
| `plate_samples` | Trích ảnh xe dừng từ video hoặc playback, dùng phiếu cân để tìm giờ, máy đọc trước, trang dán nhãn | Video giả lập và ảnh biển số công khai |
| `gate_bell` | Bấm chuông cho xe ra từ điện thoại qua Tailscale, dùng rơ-le USB (làm ở một phiên khác) | Rơ-le giả lập |

**Chưa phần nào chạy với thiết bị, video hay phiếu cân thật của trạm.**

Mô hình có sẵn (fast-plate-ocr `cct-s-v2-global-model` và bộ tìm biển `yolo-v9-s-608`, thư viện dùng
giấy phép MIT) có hỗ trợ biển Việt Nam. Ghép 10 biển thật vào khung Full HD ở 3 cỡ: đúng 28/30, 2 lần sai
đều có độ tin thấp. Phép thử này dễ hơn thực tế: không có biển bẩn, đèn pha, ban đêm. Biển bị cắt mép
thì máy có thể đọc thiếu số mà vẫn báo chắc.

## Cài đặt

Cần Windows 10/11 64-bit, Git, **Python 3.13** (đừng dùng 3.14) và Internet cho lần đầu.

```powershell
git clone --single-branch -b feat/bien-so https://github.com/thesipham1401/emde.git bien-so
cd bien-so
py -3.13 -m venv .venv
.venv\Scripts\python -m pip install -r requirements.txt -r gate_bell/requirements.txt
.venv\Scripts\python -m pip install onnxruntime pyyaml rich tqdm pytest pillow
.venv\Scripts\python -m pip install --no-deps fast-plate-ocr open-image-models
.venv\Scripts\python -m pytest -q
```

- `--no-deps` là cố ý: cài thường sẽ kéo thêm một bản OpenCV khác, làm hỏng `--chon-vung`.
- OpenCV được ghim ở 4.12.0.88, đừng nâng: bản 4.14 bị lỗi khi thoát, sau khi kết nối đầu ghi hỏng.

## Việc tiếp theo

1. Lấy khoảng 1 giờ video ban ngày và 1 giờ ban đêm (luồng chính), kèm phiếu cân dạng `.xlsx` hoặc `.csv`.
2. Chạy:
   ```powershell
   .venv\Scripts\python -m plate_samples video "E:\video tram can" --phieu "E:\phieu.xlsx" --ca-ngay --chon-vung
   .venv\Scripts\python -m plate_samples doc-bien
   .venv\Scripts\python -m plate_samples dan-nhan
   ```
3. So số lượt xe tìm được với số xe thực tế.
4. Khi có khoảng 100 xe do người xác nhận (`cach_gan` = `nguoi`), đo tỉ lệ mô hình đọc đúng. Lệnh chấm
   điểm chưa có, cần viết. Nhãn `tu_dong` không dùng để chấm điểm.
5. Dựa vào kết quả đó quyết định có train hay không, rồi thiết kế phần mềm chạy ở trạm.

Cách lấy thẳng từ đầu ghi và các tuỳ chọn khác nằm trong `README.md`. Lần đầu nối đầu ghi hãy thêm
`--thu` để chụp một ảnh, so đồng hồ trên ảnh; lệch 7 giờ thì thêm `--gio dia-phuong`.

## Còn chưa biết

- CPU, RAM và phiên bản Windows của máy ở trạm cân.
- Tên phần mềm cân, và phiếu cân xuất ra có những cột nào.
- Đồng hồ máy cân và đầu ghi lệch nhau bao nhiêu (tuỳ chọn `--lech`).
- Phần chuông: điện áp và công suất chuông, có in phiếu cho từng xe không.

## Lưu ý

- Repo GitHub của dự án đang công khai: không đưa ảnh xe, video, phiếu cân hay mật khẩu lên đó.
  `.gitignore` đã chặn ảnh, video, CSV và Excel.
- Không nhập mật khẩu đầu ghi vào lệnh; công cụ tự hỏi, hoặc đọc biến môi trường `NVR_PASSWORD`.
