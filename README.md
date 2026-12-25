# Trích ảnh mẫu biển số ở trạm cân

Lấy video từ đầu ghi, tìm những lúc xe dừng trên bàn cân và lưu vài ảnh nét của mỗi lượt,
để chấm điểm hoặc huấn luyện mô hình đọc biển số.

## Cài đặt

    pip install -r requirements.txt

## Cách 1: từ tệp video đã xuất (nên dùng, nhanh hơn)

Xuất video từ đầu ghi ra USB hoặc bằng phần mềm của hãng, rồi chạy trong thư mục này:

    python -m plate_samples video "E:\video tram can" --chon-vung

`--chon-vung` mở hình đầu tiên để kéo chuột quanh bàn cân. Nên dùng, để xe chạy ngoài đường
không làm nhiễu. Lệnh in ra `--vung x,y,rộng,cao` để dùng lại lần sau.

## Cách 2: xem lại trực tiếp từ đầu ghi (Hikvision, Dahua)

Thử kết nối và giờ trước, chỉ chụp 1 ảnh:

    python -m plate_samples playback --hang hikvision --ip 192.168.1.10 --kenh 1 --user admin ^
        --tu "2026-12-26 08:00" --den "2026-12-26 09:00" --thu

So đồng hồ in trên ảnh với giờ `--tu`. Lệch 7 giờ thì thêm `--gio dia-phuong`. Đúng rồi thì bỏ
`--thu` để chạy thật. Một số firmware bỏ qua giờ bắt đầu; gặp máy như vậy hãy dùng cách 1.

Mật khẩu được hỏi khi chạy, hoặc lấy từ biến môi trường `NVR_PASSWORD`. Đầu ghi phát theo tốc độ
thật nên 1 giờ video mất khoảng 1 giờ.

## Cả ngày video: dùng phiếu cân cũ

Xuất phiếu cân ra Excel (.xlsx) hoặc CSV rồi thêm `--phieu`. Công cụ chỉ xem 30 giây trước và 30 giây
sau mỗi giờ cân, và ghi biển số trên phiếu vào cột `bien_so_phieu`. Dùng được với cả hai cách:

    python -m plate_samples video "E:\video tram can" --phieu "E:\phieu.xlsx" --chon-vung
    python -m plate_samples playback --hang hikvision --ip 192.168.1.10 --user admin ^
        --phieu "E:\phieu.xlsx" --toi-da 100

- Cột giờ và cột biển số được tự nhận ra. Nhận sai thì chỉ rõ: `--cot-gio "Giờ cân 1" "Giờ cân 2"`,
  `--cot-bien "Số xe"`. Ngày viết dạng ngày/tháng/năm.
- `--toi-da 100` lấy 100 lần cân rải đều. `--tu`, `--den` giới hạn khoảng ngày khi dùng playback.
- Đồng hồ hai máy lệch nhau thì thêm `--lech SỐ_GIÂY` (đầu ghi nhanh hơn: số dương). Công cụ báo khi
  có ít phiếu khớp với xe.
- Với tệp video, giờ bắt đầu lấy từ tên tệp. Tên không có giờ thì thêm `--bat-dau "2026-12-26 08:00"`.

## Kết quả

    mau/co_xe/         ảnh lượt dừng có xe
    mau/nghi_trong/    lượt dừng giống bàn cân trống; xem lướt rồi hãy xoá
    mau/danh_sach.csv  danh sách ảnh, mở bằng Excel, điền biển số vào cột bien_so
                       (bien_so_phieu là biển trên phiếu, có thể gõ sai: nhìn ảnh rồi mới chép sang)

`su_kien` giống nhau nghĩa là cùng một lượt xe: khi chia tập huấn luyện và tập chấm điểm, phải để
các ảnh đó cùng một bên. Chạy lại với video cũ sẽ được bỏ qua, nhãn đã điền không mất.

Ảnh và video xe thật đã nằm trong `.gitignore`. Không commit chúng: repo này công khai.

## Dán nhãn khi phiếu sai hoặc thiếu

Cài mô hình đọc biển số một lần (`--no-deps` để không đè lên OpenCV đang có):

    python -m pip install onnxruntime pyyaml rich tqdm
    python -m pip install --no-deps fast-plate-ocr open-image-models

Rồi chạy hai lệnh:

    python -m plate_samples doc-bien     máy đọc trước biển số trên mọi ảnh
    python -m plate_samples dan-nhan     mở trang web trên máy này để xác nhận

Trang web so biển máy đọc với biển trên phiếu. Enter: lưu và sang xe tiếp. Mũi tên lên: lấy biển máy đọc.
Mũi tên xuống: lấy biển trên phiếu. F8: không đọc được. F9: không có xe. Ảnh không rời khỏi máy.

Thiếu phiếu: thêm `--ca-ngay` vào lệnh `video` để quét hết video, phiếu có đến đâu gợi ý đến đó.

Cột `cach_gan` ghi `nguoi` hay `tu_dong`. Chỉ dùng nhãn `nguoi` để chấm điểm mô hình; nhãn `tu_dong`
(nút "Nhận hết xe trùng nhau") chỉ nên dùng để huấn luyện.

## Test

    python -m pytest -q
