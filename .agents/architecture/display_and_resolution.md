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
- Cấu hình chung cho toàn bộ emulator & theo độ phân giải: `./config/global.conf`.
- Các key quan trọng:
  - `width`: Chiều rộng màn hình ảo của game (lưu trong `game.conf`).
  - `height`: Chiều cao màn hình ảo của game (lưu trong `game.conf`).
  - `rotation_<width>x<height>`: Góc xoay toàn cục cho từng độ phân giải (`0`, `1`, `2`, `3` tương ứng 0°, 90°, 180°, 270° - lưu trong `global.conf`, tất cả game cùng độ phân giải đều dùng chung).
  - `scaleQuality_<width>x<height>`: Chế độ làm mượt toàn cục cho từng độ phân giải (`0`: Tắt/Nearest, `1`: Bật/Linear - lưu trong `global.conf`, tất cả game cùng độ phân giải đều dùng chung).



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
- **Đồng nhất màu nền & viền ngoài (Letterbox/Pillarbox)**: Trước mỗi lần gọi `SDL_RenderClear(mRenderer)` (trong `drawFrame`, hiển thị menu, đổi độ phân giải), luôn gọi `SDL_SetRenderDrawColor(mRenderer, 0, 0, 0, 255)`. Tránh tình trạng các hàm vẽ UI (crosshair, bàn phím ảo, menu text/dialogs) làm thay đổi draw color trên renderer dẫn đến vùng viền ngoài game bị đổi màu không đồng nhất.
- **Cập nhật tức thời chế độ Mượt hình ảnh (Scale Quality)**: Trong SDL2, `SDL_HINT_RENDER_SCALE_QUALITY` chỉ có hiệu lực tại thời điểm tạo texture (`SDL_CreateTexture`). Do đó, khi thay đổi chế độ Mượt hình ảnh trong menu, C++ phải hủy và tạo lại `mTexture` ngay lập tức để áp dụng chế độ lọc hình ảnh (Linear/Nearest) mới mà không cần chờ khởi động lại hoặc thay đổi độ phân giải.

