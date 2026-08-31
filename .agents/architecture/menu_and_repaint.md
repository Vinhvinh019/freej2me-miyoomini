# Kiến trúc: Menu Overlay & Luồng Buộc Vẽ Lại (Force Repaint) Sau Khi Thoát Menu

Tài liệu này mô tả chi tiết cơ chế hoạt động của Menu Hệ thống (C++ SDL2 Overlay) và luồng đồng bộ/buộc vẽ lại màn hình game giữa C++ và Java sau khi đóng menu.

---

## 1. Bản chất vấn đề khi thoát Menu

Trước đây, khi mở Menu hệ thống trong C++:
1. Tiến trình C++ (`sdl2_core.cpp`) vẽ Menu UI đè lên `mRenderer` thông qua `draw_menu_ui()` / `draw_new_game_menu_ui()`.
2. Trong Java (`Anbu.java`), cờ `guideShowing = true` chặn luồng `painter.run()` gửi frame qua pipe stdout để tiết kiệm tài nguyên.
3. Khi người dùng bấm thoát menu:
   - C++ đặt `menu_active = false` và gửi lệnh `0x02` (CMD_CLOSE_MENU) sang Java.
   - Trong vòng lặp `startStreaming()`, C++ đọc pipe qua `readExactTimeout(header, 8, 16)`.
   - Nếu Java chưa gửi frame mới kịp thời (hoặc đối với các ứng dụng tĩnh như `CheeStore`, ứng dụng dạng Form/List hoặc các game không có game-loop 60fps liên tục), `readExactTimeout` trả về `0` (timeout).
   - Khi timeout, C++ **không vẽ lại bất kỳ thứ gì** lên `mRenderer`, khiến màn hình SDL vẫn giữ nguyên hình ảnh buffer trước đó (**Giao diện Menu**).
   - Java nhận lệnh `0x02` và gọi `forceRepaint()`. Tuy nhiên, `forceRepaint()` cũ chỉ gọi `Canvas.repaint()` (vốn không hoạt động với `GameCanvas` rỗng hoặc các `Displayable` dạng `Form`/`List`, hoặc bị nghẽn luồng EDT), dẫn tới Java không đẩy frame nào qua pipe.
   - **Hậu quả**: Mặc dù logic game đã tiếp tục chạy, nhưng màn hình hiển thị vẫn bị kẹt ở Menu, tạo cảm giác máy bị đơ/treo.

---

## 2. Kiến trúc giải pháp xử lý 2 tầng (Two-Tier Screen Restoration)

Để đảm bảo màn hình game lập tức trở lại ngay khi thoát menu trong 100% trường hợp (kể cả game tĩnh, game động, Form, Canvas hay GameCanvas), hệ thống áp dụng cơ chế 2 tầng:

```
[Người dùng đóng Menu]
         |
         +---------------------------------------+
         |                                       |
         v (Tầng 1: C++ Phục hồi Tức thời 0ms)   v (Tầng 2: Java Đồng bộ & Cập nhật mới)
+------------------------------------+   +------------------------------------+
| C++ SDL2 Core                      |   | Java Core (Anbu / LCDUI)           |
| - Phát hiện menu vừa đóng          |   | - Nhận lệnh 0x02 (CMD_CLOSE_MENU)  |
|   (menu_was_active -> true)        |   | - guideShowing = false             |
| - Lập tức gọi drawFrame(frame,...) |   | - Gọi forceRepaint():              |
|   với mTexture & frame buffer đã lưu|   |   + Canvas.repaint()               |
| - Màn hình quay lại game trong 0ms |   |   + Displayable.render()           |
|   không phụ thuộc vào Java Pipe!   |   |   + callSerially trên EDT          |
+------------------------------------+   |   + MobilePlatform.painter.run()   |
                                         | - Frame mới được gửi qua Pipe     |
                                         +------------------------------------+
                                                         |
                                                         v
                                         +------------------------------------+
                                         | C++ nhận frame mới từ Pipe         |
                                         | Cập nhật mTexture & vẽ frame mới   |
                                         +------------------------------------+
```

---

## 3. Chi tiết triển khai các tầng

### Tầng 1: Phục hồi tức thời phía C++ (`sdl2_core.cpp`)
- Khi `menu_active` chuyển từ `true` sang `false` (trong `startStreaming()`):
  - Nhận diện trạng thái `menu_was_active`.
  - Kiểm tra `frame != nullptr && mTexture != nullptr`.
  - Ngay lập tức gọi `drawFrame(frame, mTexture, pitch, &dest)` để xóa bỏ hoàn toàn giao diện Menu trên renderer và vẽ lại nội dung game cuối cùng.
  - Xử lý tương tự khi `header_state == 0` sau khi menu vừa đóng hoặc khi thoát các menu con.

### Tầng 2: Chuẩn hóa cơ chế buộc vẽ lại phía Java (`Anbu.java` & `Displayable.java`)
- `Displayable.render()`: Đổi phạm vi truy cập thành `public` để mọi màn hình hiển thị MIDP (`Form`, `List`, `TextBox`, `Alert`) đều có thể được yêu cầu vẽ lại nội dung.
- `Anbu.forceRepaint()`:
  1. Lấy `Display` hiện tại qua `Mobile.getActiveDisplay()`.
  2. Nếu `current instanceof Canvas`: gọi `((Canvas) current).repaint()`.
  3. Nếu `!(current instanceof Canvas)`: gọi `current.render()`.
  4. Đẩy thêm tác vụ qua `Display.callSerially()` để đảm bảo an toàn luồng với EDT của LCDUI.
  5. Gọi trực tiếp `Mobile.getActivePlatform().painter.run()` để đảm bảo frame hiện tại trong `MobilePlatform.lcd` được đóng gói và đưa vào hàng đợi `pendingFrameBuffers` gửi sang C++.

---

## 4. Nguyên tắc bảo trì
1. **Không tạo độ trễ chờ đợi I/O**: C++ luôn có sẵn bản sao khung hình gần nhất trong `frame` và `mTexture`. Khi tắt bất kỳ menu hoặc dialog nào, C++ phải chủ động vẽ lại khung hình này ngay.
2. **Bao phủ toàn diện các loại Displayable**: Đảm bảo cả `Canvas`, `GameCanvas`, và các component `Displayable` UI khác đều có phương thức làm mới dữ liệu hình ảnh.

---

## 5. Kiến trúc Menu C++ 2 Cấp (Hierarchical 2-Level Menu)

Để giao diện gọn gàng, trực quan và không bị quá tải tùy chọn trên màn hình máy cầm tay (3.5 inch 640x480), hệ thống chia cấu trúc Menu thành 2 cấp:

```
[MENU CHÍNH (Cấp 1)]
  ├── [Khay Session Switcher] (Thêm game + / Chuyển Session / [X] Đóng game)
  ├── 1. Tốc độ game          (x0.5 ... x20.0 - Trái/Phải trực tiếp)
  ├── 2. Hiển thị ➔           (Bấm A / Phải để vào Menu con CẤU HÌNH HIỂN THỊ)
  ├── 3. Điều khiển ➔         (Bấm A / Phải để vào Menu con CẤU HÌNH ĐIỀU KHIỂN)
  └── 4. Chạy ẩn dưới nền     (Bật / Tắt - Switch Capsule trực tiếp)

      │
      ├──> [CẤU HÌNH HIỂN THỊ (Cấp 2 - MENU_LEVEL_DISPLAY)]
      │      ├── 1. Độ phân giải     (240x320, 320x240, ...)
      │      ├── 2. Xoay màn hình    (0°, 90°, 180°, 270°)
      │      ├── 3. Mượt hình ảnh    (Bật / Tắt Linear Filtering)
      │      └── 4. Hiển thị FPS     (Tắt / Vị trí 1..4)
      │      └── [B / Select]: Quay lại Menu Chính
      │
       └──> [CẤU HÌNH ĐIỀU KHIỂN (Cấp 2 - MENU_LEVEL_CONTROLS)]
              ├── 1. Loại phím di chuyển (Phím điều hướng / Phím số 2 4 6 8 - Trái/Phải/A)
              ├── 2. Loại phím OK        (Phím giữa / Phím số 5 - Trái/Phải/A)
              ├── 3. Thiết lập bàn phím  (Bấm A / Start để kích hoạt wizard gán phím)
              ├── 4. Hiển thị mã phím    (Bật / Tắt)
              └── [B / Select]: Quay lại Menu Chính
```
