# Kiến trúc: Quản Lý File Game & Menu Di Chuyển / Đổi Tên MIDlet

Tài liệu này mô tả chi tiết kiến trúc quản lý tệp tin JAR, cấu trúc Manifest MIDlet, cơ chế duyệt thư mục, di chuyển tệp và quy tắc đổi tên tự động theo thông tin MIDlet trong FreeJ2ME SDL2 Core.

---

## 1. Tổng quan & Luồng hoạt động

```
[New Game Menu (C++)]
          |
   (Bấm phím Y / Chuyển)
          v
[open_move_game_dialog()]
  - Đọc danh sách thư mục cùng cấp (sibling folders)
  - Quét file JAR để trích xuất MIDlet-Name & MIDlet-Version từ META-INF/MANIFEST.MF
  - Nếu tên MIDlet khác tên file hiện tại:
    + Thêm mục đầu danh sách: "[RENAME] <Tên_Mới>.jar"
  - Thêm các thư mục cùng cấp: "[DIR] <Tên_Thư_Mục>"
          |
  (Người dùng chọn mục bằng Lên/Xuống)
          |
   (Bấm A / Xác nhận)
          v
[execute_move_game()]
  - Nếu chọn mục [RENAME]:
    + Đổi tên file ngay tại thư mục hiện tại
    + Cập nhật tên trong danh sách game mới và dọn dẹp cache icon
  - Nếu chọn mục [DIR]:
    + Di chuyển file sang thư mục đích
    + Dọn dẹp cache icon và xóa game khỏi danh sách thư mục hiện tại
```

---

## 2. Trích xuất Thông tin MIDlet từ tệp JAR (C++)

Một tệp `.jar` thực chất là tệp nén định dạng ZIP tiêu chuẩn (PKZip).
Entry chứa thông tin mô tả ứng dụng là `META-INF/MANIFEST.MF`.

### 2.1. Đọc và giải nén MANIFEST.MF
1. C++ mở file JAR ở chế độ binary.
2. Quét Header / Central Directory của ZIP để tìm entry `META-INF/MANIFEST.MF` (không phân biệt hoa thường).
3. Đọc dữ liệu:
   - Nếu `compression_method == 0` (STORED / không nén): Đọc trực tiếp.
   - If `compression_method == 8` (DEFLATED): Sử dụng thuật toán giải nén DEFLATE siêu nhẹ (Tiny Inflate / `tinf`) nhúng trực tiếp trong C++, không phụ thuộc thư viện ngoài.

### 2.2. Phân tích (Parse) Manifest
- Chuẩn manifest hỗ trợ xuống dòng kèm dấu cách thụt đầu dòng (line continuation).
- Trích xuất:
  - `MIDlet-Name`: Tên chính của game.
  - `MIDlet-1`: Tên dự phòng nếu không có `MIDlet-Name` (lấy phần tử đầu tiên trước dấu phẩy).
  - `MIDlet-Version`: Phiên bản của ứng dụng (ví dụ: `1.0.0`, `1.2.4`).
- Làm sạch tên (`sanitize`):
  - Loại bỏ các ký tự cấm trên hệ điều hành / FAT32: `\ / : * ? " < > |` và mã điều khiển `< 32`.
  - Cắt bỏ khoảng trắng và dấu chấm ở cuối chuỗi.

---

## 3. Quy tắc Đổi tên & Xử lý Trùng lặp (Collision Resolution)

Khi mục **"[RENAME] <Tên_Mới>.jar"** được tạo:

1. **So sánh tên**:
   - Tên file hiện tại (bỏ đuôi `.jar`) so với `midlet_name`.
   - Nếu giống nhau hoặc không đọc được `midlet_name`: Không hiển thị mục `[RENAME]`.
2. **Xử lý trùng tên tại thư mục hiện tại**:
   - Tên cơ sở: `target_name = midlet_name`.
   - Nếu file `root/target_name.jar` đã tồn tại:
     - Nếu có `midlet_version`: Đặt tên thành `midlet_name (v{version}).jar` (ví dụ: `Contra 4 (v1.0.1).jar`).
     - Nếu vẫn tồn tại hoặc không có version: Đặt tên thành `midlet_name (v{version}) (1).jar`, `(2).jar`, ... cho đến khi không bị trùng.
3. **Thực hiện đổi tên**:
   - Gọi `move_file(src_path, dst_path)`.
   - Dọn dẹp cache icon/boxart liên quan và cập nhật lại danh sách game.

---

## 4. Giao diện & Trải nghiệm Người dùng (UI/UX)

- **Danh sách đồng nhất**:
  - Dòng trên cùng (nếu khác tên): `[RENAME] Tên_Mới.jar`
  - Các dòng tiếp theo: `[DIR] Thư_Mục_A`, `[DIR] Thư_Mục_B`, ...
- **Phím điều khiển**:
  - `Lên / Xuống`: Di chuyển chọn trong danh sách.
  - `Phím A / Start`: Thực hiện tác vụ đã chọn (Đổi tên hoặc Chuyển thư mục).
  - `Phím B / Select`: Hủy bỏ.

---

## 5. Quy tắc Xóa Game & Trách nhiệm Đơn nhất (Single Responsibility)

1. **Trách nhiệm xóa file**:
   - Toàn bộ thao tác xóa file vật lý (`.jar`), boxart (`.bmp`, `.png`) trên thẻ nhớ do **C++ (`execute_delete_game`) quản lý trực tiếp** vì C++ nắm giữ chính xác đường dẫn tuyệt đối của game được chọn.
2. **Tránh xung đột chỉ số (Index Shift Collision)**:
   - C++ **KHÔNG gửi lệnh xóa file theo chỉ số mảng (`CMD_DELETE_GAME_FILE`) sang Java**.
   - Nếu game bị xóa đang chạy trong một session, C++ chỉ gửi lệnh đóng session tương ứng `CMD_CLOSE_GAME_SESSION (0x0E)` sang Java kèm `session_idx` để Java giải phóng tài nguyên mà không can thiệp vào file hệ thống.

