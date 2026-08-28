# Kiến trúc: Luồng Xử lý Input, Điều phối Sự kiện (Event Dispatch) & Hiển thị

Tài liệu này mô tả chi tiết kiến trúc luồng dữ liệu input từ phần cứng (C++ SDL2) sang Java (FreeJ2ME/Anbu) và luồng điều phối khung hình hiển thị (Render Flow).

---

## 1. Thành phần kiến trúc

```
+-----------------------------------------------------------------------------------------+
|                                  C++ SDL_INTERFACE                                      |
|                                                                                         |
|  [Phần cứng Gamepad / Phím]                                                             |
|           │                                                                             |
|           ▼                                                                             |
|  [startCapturing()] ──> SDL_WaitEventTimeout(10ms)                                      |
|           │             (Phản hồi tức thời 0ms khi có event, CPU 0% khi rảnh)           |
|           ▼                                                                             |
|  [sendKey()] ─────────> Ghi 5-byte packet vào pipe stderr + fflush()                    |
+-----------------------------------------------------------------------------------------+
                                    │  Pipe (stderr)
                                    ▼
+-----------------------------------------------------------------------------------------+
|                                    JAVA CORE                                            |
|                                                                                         |
|  [Anbu-InputThread] ──> keys.read() blocking loop (Đọc tức thời 0ms)                    |
|           │                                                                             |
|           ▼                                                                             |
|  [MobilePlatform] ────> Mobile.getActivePlatform().keyPressed(mobikey)                  |
|                         (Chỉ gửi tới Game đang active, game nền bị cô lập 100%)         |
|           │                                                                             |
|           ▼                                                                             |
|  [Display.callSerially] ──> Event Dispatch Thread (EDT) với wait() / notifyAll()        |
|                             (Thực thi callback game ngay tức khắc 0ms)                  |
|           │                                                                             |
|           ▼                                                                             |
|  [MIDlet / GameCanvas] ───> Xử lý logic & gọi repaint() / flushGraphics()               |
|                                         │                                               |
|           +─────────────────────────────+─────────────────────────────+                 |
|           │ (Game chạy ngầm)                                          │ (Game Active)   |
|           ▼                                                           ▼                 |
|  [Sleep 50ms (max 20 FPS)]                                  [Anbu.painter.run()]        |
|  [KHÔNG gửi frame qua pipe]                                 [Overload Guard 120 FPS]    |
|                                                                       │                 |
|                                                                       ▼                 |
|                                                             [pendingFrameBuffers(1)]    |
|                                                                       │                 |
|                                                                       ▼                 |
|                                                             [Anbu-RenderThread]         |
|                                                             [Gửi RGB565 qua stdout]     |
+-----------------------------------------------------------------------------------------+
                                    │  Pipe (stdout)
                                    ▼
+-----------------------------------------------------------------------------------------+
|                                  C++ SDL_INTERFACE                                      |
|                                                                                         |
|  [startStreaming()] ──> readExactTimeout() ──> SDL_UpdateTexture()                      |
|                         ──> SDL_RenderCopyEx() ──> SDL_RenderPresent()                  |
+-----------------------------------------------------------------------------------------+
```

---

## 2. Nguyên tắc hoạt động & Bảo trì

### a. Luồng Input (Zero Delay & Isolation)
1. **Phía C++**:
   - Vòng lặp `startCapturing()` dùng `SDL_WaitEventTimeout(&event, 10)` để nhận sự kiện ngay khi có phím bấm, không đặt hàm `SDL_Delay` hay frame limiter nhân tạo trong luồng input.
   - Khi có nút bấm, đóng gói 5 bytes (`bytes[0] = type | pressed`, `bytes[1..4] = keycode`) và ghi vào `stderr`, lập tức gọi `fflush(stderr)`.
2. **Phía Java**:
   - Luồng `Anbu-InputThread` chạy độc lập, đọc trực tiếp từ `keys` (InputStream của stderr).
   - Chỉ chuyển tiếp phím bấm tới `Mobile.getActivePlatform()`. Game chạy ngầm (`p != getActivePlatform()`) hoàn toàn không nhận sự kiện nào.
   - `Display.callSerially()` sử dụng hàng đợi đồng bộ đánh thức tức thời qua `notifyAll()`, đảm bảo thứ tự thực thi chuẩn FIFO và độ trễ 0ms.

### b. Tốc độ Game (Speed Multiplier)
- Tốc độ chạy game và số lượng khung hình do `Mobile.getSpeedMultiplier()` điều khiển thông qua việc co giãn thời gian ảo (`currentTimeMillis()`, `nanoTime()`, `sleep()`, `wait()`).
- Luồng render không được bóp nghẹt FPS dưới mức `speedMultiplier * 60`.

### c. Chống quá tải (Overload Guard)
- Khi một game chưa tối ưu gọi `repaint()` / `flushGraphics()` quá dày đặc trong vòng lặp:
  - `painter.run()` kiểm tra khoảng cách thời gian giữa 2 lần render (`minIntervalMs`), bỏ qua việc sao chép pixel nếu vượt ngưỡng tối đa an toàn.
  - Hàng đợi `pendingFrameBuffers` có kích thước 1 và sử dụng phương thức không khóa `offer(data)`. Nếu frame trước chưa được gửi xong, frame dư thừa sẽ bị hủy bỏ ngay lập tức, không gây tồn đọng trễ.

### d. Kiểm soát Game chạy ngầm (Background Session)
- Trong `MobilePlatform.flushGraphics()` và `MobilePlatform.repaint()`:
  - Nếu `this != Mobile.getActivePlatform()`: Luồng gọi sẽ tạm dừng `Thread.sleep(50)` (giới hạn tối đa 20 FPS) và không kích hoạt `painter.run()`.
- Nhờ đó, game chạy ngầm vừa tiếp tục duy trì trạng thái logic nhẹ nhàng, vừa không tiêu tốn CPU/băng thông đồ họa của hệ thống.

### e. Điều phối Bàn phím ảo trong Đa phiên (Virtual Keyboard & Multi-session)
- `VirtualKeyboard.java` lấy trực tiếp `Display` và `Displayable` của game đang active (`Mobile.getActiveDisplay().getCurrent()`).
- Phân loại trực tiếp loại màn hình đang active để điều phối:
  - **`Form`**: Lấy `TextField` đang focus trực tiếp từ chính instance `Form` (`form.getFocusedTextField()`), không dùng biến tĩnh toàn cục `Mobile.tf` để tránh tình trạng ký tự bị gõ nhầm vào game chạy ngầm.
  - **`TextBox`**: Thêm/xóa ký tự trực tiếp trên `TextBox` và gọi `notifySetCurrent()`.
  - **`Canvas` / Màn hình tùy chỉnh**: Gửi sự kiện `keyPressed(c)` và `keyReleased(c)` trực tiếp tới màn hình `Canvas` của phiên đang hoạt động.
- Khi chuyển đổi phiên (`Mobile.switchToSession`), reset con trỏ `tf = null` để đảm bảo cô lập 100% giữa các game.

