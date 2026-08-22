# Kiến trúc: Hiển thị, Độ phân giải, Góc xoay & Luồng Video SDL

Tài liệu này mô tả chi tiết luồng dữ liệu đồ họa giữa Java (Core Emulator) và C++ (`sdl_interface`).

---

## 1. Thành phần kiến trúc

```
+-------------------------------------------------------------------+
|                            JAVA CORE                              |
|                                                                   |
|  [MobilePlatform]  -->  lcd (PlatformImage / BufferedImage)       |
|       ^                                |                          |
|       |                                v                          |
|  [Anbu.painter]    -->  freeFrameBuffers / pendingFrameBuffers    |
|                                        |                          |
|                                        v                          |
|  [processAndSendFrame] -->  8-byte Header + RGB565 Frame Bytes    |
+----------------------------------------|--------------------------+
                                         | Pipe (stdout -> stdin)
                                         v
+-------------------------------------------------------------------+
|                        C++ SDL_INTERFACE                          |
|                                                                   |
|  [readExactTimeout]     -->  8-byte Header                        |
|                                [0x55, 0xAA, W_hi, W_lo, H_hi,     |
|                                 H_lo, rot, 0]                     |
|                                        |                          |
|  [Dynamic Texture]      -->  SDL_DestroyTexture / CreateTexture   |
|                              (nếu W, H hoặc rot thay đổi)         |
|                                        |                          |
|  [drawFrame / Scale]    -->  getDestinationRect(W, H) [Aspect Fit]|
|                              SDL_RenderCopy                       |
+-------------------------------------------------------------------+
```

---

## 2. Quản lý Độ phân giải & Góc xoay

### a. Lưu trữ cấu hình
- Mỗi game có file cấu hình riêng: `./config/<appname>/game.conf` (hoặc `appname+W+H`).
- Các key quan trọng:
  - `width`: Chiều rộng màn hình ảo (ví dụ `128`, `240`, `320`, `360`, `640`).
  - `height`: Chiều cao màn hình ảo (ví dụ `128`, `160`, `240`, `320`, `480`, `640`).
  - `rotation_<width>x<height>`: Góc xoay độc lập cho từng độ phân giải (`0`, `1`, `2`, `3` tương ứng 0°, 90°, 180°, 270°).

### b. Khởi động & Đồng bộ
1. Khi nạp game (`loadJar`):
   - Đọc `width` & `height` từ `game.conf`.
   - Nếu khác giá trị mặc định/dòng lệnh, gọi `resizeLCD(width, height)`.
   - `resizeLCD` tự động cập nhật `Anbu.instance.setLcdDimensions(width, height)`.
2. Khi khởi chạy giao diện C++ (`sdl.start()`):
   - Truyền đúng kích thước thực tế sau khi nạp cấu hình `game.conf`.

### c. Gửi khung hình qua Pipe
- Mỗi frame bắt đầu bằng **8 bytes header**:
  - Byte 0: `0x55` (Magic byte 1)
  - Byte 1: `0xAA` (Magic byte 2)
  - Byte 2-3: `effectiveWidth` (Big-endian uint16)
  - Byte 4-5: `effectiveHeight` (Big-endian uint16)
  - Byte 6: `screenRotation` (0: 0°, 1: 90°, 2: 180°, 3: 270°)
  - Byte 7: `0` (Reserved)
- Tiếp theo là `effectiveWidth * effectiveHeight * 2` bytes dữ liệu pixel RGB565.

---

## 3. Quy tắc bảo trì & mở rộng
- **Không tự thêm biến kích thước rời rạc**: Luôn lấy `lcdWidth` và `lcdHeight` từ `Mobile.getActivePlatform()`.
- **Không khởi động lại tiến trình C++ khi đổi độ phân giải/góc xoay**: C++ tự nhận diện header thay đổi và tự cấp phát lại `mTexture` cùng bộ đệm tức thời.
