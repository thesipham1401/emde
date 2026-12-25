# Bấm chuông cho xe ra từ xa

Chạy trên máy tính trạm cân. Mở trang trên điện thoại hoặc máy tính có Tailscale, bấm **Cho xe ra**,
rơ-le USB đóng 1,5 giây và chuông kêu. Nút bấm cũ vẫn dùng như trước.

## Chạy thử khi chưa có rơ-le

Trong thư mục `bien-so`:

    pip install -r gate_bell/requirements.txt
    python -m gate_bell --gia-lap

Trên máy trạm mở `http://localhost:8080`. Windows hỏi về tường lửa thì bấm Cancel, rồi làm phần dưới.

## Mở cho điện thoại qua Tailscale

1. Mở PowerShell bằng quyền quản trị (Run as administrator) trên máy trạm, chạy một lần:

       New-NetFirewallRule -DisplayName "Chuong tram can" -Direction Inbound -Protocol TCP -LocalPort 8080 -RemoteAddress 100.64.0.0/10 -Action Allow

2. Trên điện thoại bật Tailscale, mở `http://TÊN-MÁY-TRẠM:8080`, hoặc dùng địa chỉ 100.x.x.x của máy trạm.
   Rồi chọn "Thêm vào màn hình chính".
3. Không vào được dù Tailscale đã nối: trong Windows Defender Firewall > Inbound Rules, xoá các dòng
   **chặn** (Block) có tên Python do lần bấm Cancel tạo ra.

Trong trang quản trị Tailscale, chọn máy trạm > **Disable key expiry**. Trên máy trạm, bật
**Run unattended** trong menu Tailscale và tắt chế độ ngủ của Windows.

Chỉ thiết bị trong mạng Tailscale và chính máy trạm mở được trang. Ai trong mạng Tailscale đó cũng bấm
được chuông.

## Lắp rơ-le

Dùng module rơ-le USB 1 kênh chip CH340, loại nhận lệnh `A0 01 01 A2` / `A0 01 00 A1` (LCUS-1).

1. **Chưa nối dây chuông.** Cắm rơ-le vào USB, xem cổng COM của nó:

       python -m gate_bell --liet-ke

   Đầu cân cũng có thể dùng cáp USB-SERIAL CH340. Rút rơ-le ra, chạy lại lệnh: cổng nào biến mất thì
   đó là rơ-le. Đừng chọn nhầm cổng của đầu cân.
2. Chạy `python -m gate_bell --com COM5` (thay bằng cổng vừa tìm) rồi bấm thử, phải nghe rơ-le kêu tách hai lần.
3. Ngắt điện chuông, nối COM và NO của rơ-le song song với hai dây của nút bấm. Chuông 220V thì nhờ thợ
   điện; chuông công suất lớn thì đóng qua rơ-le trung gian hoặc contactor.

Nếu máy treo đúng lúc chuông đang kêu, rút dây USB của rơ-le là chuông tắt. Chương trình cũng tự tắt
rơ-le mỗi khi khởi động.

## Tự chạy khi mở máy

Cài Python từ python.org (chọn "Install for all users"), không dùng bản Microsoft Store. Mở PowerShell bằng quyền
quản trị trong thư mục `bien-so`, thay COM5 cho đúng:

    pip install -r gate_bell/requirements.txt
    $a = New-ScheduledTaskAction -Execute (Get-Command python).Source -Argument '-m gate_bell --com COM5' -WorkingDirectory (Get-Location)
    $t = New-ScheduledTaskTrigger -AtStartup
    $s = New-ScheduledTaskSettingsSet -ExecutionTimeLimit ([TimeSpan]::Zero) -RestartCount 99 -RestartInterval (New-TimeSpan -Minutes 1) -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
    $c = Get-Credential "$env:COMPUTERNAME\$env:USERNAME"
    Register-ScheduledTask 'ChuongTramCan' -Action $a -Trigger $t -Settings $s -User $c.UserName -Password $c.GetNetworkCredential().Password
    Start-ScheduledTask 'ChuongTramCan'

Đó là mật khẩu Windows (không phải mã PIN). Gỡ: `Unregister-ScheduledTask 'ChuongTramCan'`.

## Tuỳ chọn

- `--giay 2` chuông kêu 2 giây (tối đa 10). `--nghi 5` nghỉ 5 giây giữa hai lần bấm. `--web 8080` cổng trang web.
- `nhat_ky_chuong.csv` ghi giờ bấm, người bấm (tên lấy từ Tailscale) và kết quả.
- Lệnh bấm tới trễ quá 5 giây do mạng chậm thì chuông không kêu, trang báo để bấm lại.
