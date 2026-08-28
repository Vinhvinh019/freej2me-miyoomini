# Kiến trúc: Quản lý Đa phiên Game (Session Manager)

Tài liệu này mô tả kiến trúc đa nhiệm (multi-game sessions), chuyển đổi game, khởi động lại game và đồng bộ file trạng thái giữa Java và C++.

---

## 1. Cấu trúc Quản lý Session (`Mobile.java`)

- `List<GameSession> sessions`: Danh sách các game đang mở song song.
- `int activeSessionIndex`: Chỉ số của game đang hiển thị và nhận tương tác điều khiển.
- `GameSession` chứa:
  - `String jarPath`: Đường dẫn file JAR.
  - `String appName`: Tên game.
  - `MobilePlatform platform`: Nền tảng ảo hóa Java LCDUI của game.
  - `Display display`: Màn hình ảo của game.
  - `MIDletLoader loader`: Bộ nạp class loader độc lập cho MIDlet.
  - `Properties properties`: Tham số manifest của game.

---

## 2. Các luồng xử lý chính

### a. Chuyển game (`switchToSession`)
1. Lưu trạng thái game hiện tại (tạm dừng âm thanh hoặc gọi `pauseApp` nếu không chạy nền).
2. Hoán đổi các tham chiếu tĩnh `platform`, `display`, `MIDlet.properties` sang game mục tiêu.
3. Tiếp tục chạy game mục tiêu (phục hồi âm thanh / gọi `startApp`).
4. Gửi tín hiệu `Anbu.instance.onSessionSwitched()` để xóa phím bấm kẹt, đồng bộ góc xoay/độ phân giải và gọi `forceRepaint()` phục hồi màn hình game mới.

### b. Khởi động lại game (`restartSession`)
- Đặt cờ `isRestartingSession = true` để ngăn `notifyDestroyed()` xóa nhầm session.
- Giải phóng tài nguyên và loader cũ của game.
- Tạo `MobilePlatform` mới, nạp lại cấu hình từ `game.conf` và chạy lại JAR tại đúng vị trí `index` trong danh sách session.
- Kết thúc khối với `isRestartingSession = false`.

### c. Đồng bộ trạng thái (`freej2me_state.txt`)
File trạng thái được đọc/ghi đồng bộ giữa Java (`Mobile.saveStateFile`) và C++ (`sdl2_core.cpp`):
- **Dòng 1**: `activeSessionIndex` (Chỉ số game đang hoạt động)
- **Dòng 2**: `sessionCount` (Số lượng game đang mở)
- **Dòng 3**: `appName0|appName1|...` (Tên các game)
- **Dòng 4**: `rootPath` (Thư mục ROMs)
- **Dòng 5**: `speed0|speed1|...` (Tốc độ riêng của từng game)
- **Dòng 6**: `res0|res1|...` (Độ phân giải riêng của từng game)
- **Dòng 7**: `rot0_0,rot0_1,...|rot1_0,rot1_1,...` (Góc xoay cho từng preset phân giải của từng game)

### d. Khởi chạy game mới (Exact Path Sync)
- Khi C++ yêu cầu khởi chạy một game mới từ danh sách ROMs, C++ ghi đường dẫn tuyệt đối chính xác của file JAR vào `/tmp/freej2me_target_jar` trước khi gửi lệnh `CMD_RUN_NEW_GAME (0x0C)`.
- Java ưu tiên đọc file tín hiệu `/tmp/freej2me_target_jar` để nạp chính xác tệp JAR mục tiêu, loại bỏ 100% rủi ro lệch chỉ số mảng giữa C++ và Java do thứ tự sắp xếp chuỗi Unicode hoặc danh sách file thay đổi.

---

## 3. Quy tắc bảo trì & mở rộng
- Khi xử lý lỗi liên quan đến Session, luôn đảm bảo không làm gián đoạn các game chạy nền khác.
- Ưu tiên đồng bộ dựa trên tham chiếu đối tượng `platform` thay vì chỉ so khớp chuỗi đường dẫn filename.

