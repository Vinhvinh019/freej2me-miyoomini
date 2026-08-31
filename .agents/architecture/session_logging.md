# Kiến trúc: Ghi Log Phiên Chạy Độc Lập (Per-Session Logging Architecture)

Tài liệu này mô tả chi tiết kiến trúc ghi log theo từng phiên chạy (session-based logging), đồng bộ giữa tầng C++ Native Launcher (`sdl_interface`) và tầng Java Emulator (`freej2me-sdl.jar`).

---

## 1. Mục tiêu & Nguyên lý thiết kế

1. **Một phiên chạy = Một file log độc lập**:
   - Mỗi lần người dùng khởi chạy giả lập (từ lúc `sdl_interface` bật lên tới khi tắt hẳn), hệ thống tự động sinh một file log riêng biệt đặt tại `logs/session_YYYYMMDD_HHMMSS.log`.
   - Tạo symbolic link hoặc file trỏ `logs/latest.log` dẫn tới phiên mới nhất để thuận tiện theo dõi và debug từ xa.
   - Tự động dọn dẹp các file log quá cũ (chỉ giữ lại 30 phiên gần nhất) để tiết kiệm dung lượng thẻ nhớ.

2. **Ghi nhận toàn diện Hành vi & Chủ thể (Actor-based Event Tracking)**:
   - Phân định rõ nguồn gốc của mọi hành vi:
     - `[User]`: Hành động do người dùng tương tác qua menu, phím bấm, switcher, hotkey.
     - `[Self]`: Hành vi do chính game Java chủ động thực hiện (gọi `notifyDestroyed`, ghi RMS, yêu cầu đổi màn hình, exception nội bộ game).
     - `[Peer]`: Thao tác từ một session game khác tác động sang (ví dụ: đóng game khác khi duyệt ROMs).
     - `[Runtime]`: Bộ nạp và quản lý session Java (`MobilePlatform`, `MIDletLoader`, `SessionManager`).
     - `[Native]`: Tầng C++ SDL2 (`sdl_interface`, render, input, video streaming, pipe IPC).

---

## 2. Luồng tạo & Chia sẻ File Log giữa C++ và Java

```
┌─────────────────────────────────────────────────────────────┐
│                 sdl_interface (C++ Launcher)                │
│  - Tạo thư mục logs/ (nếu chưa có)                          │
│  - Sinh tên file: logs/session_YYYYMMDD_HHMMSS.log          │
│  - Set environment: FREEJ2ME_SESSION_LOG=<đường_dẫn_log>    │
│  - Fork & Exec Java Process                                 │
└──────────────┬───────────────────────────────▲──────────────┘
               │                               │
               │ FREEJ2ME_SESSION_LOG          │
               ▼                               │
┌──────────────────────────────────────────────┴──────────────┐
│                    freej2me-sdl.jar (Java)                  │
│  - Đọc FREEJ2ME_SESSION_LOG                                 │
│  - Khởi tạo SessionLogger ghi chung vào cùng file log       │
│  - Format chuẩn hóa: [Timestamp] [TAG] [Actor] Nội dung     │
└─────────────────────────────────────────────────────────────┘
```

---

## 3. Định dạng chuẩn của dòng Log (Log Format Standard)

```
[YYYY-MM-DD HH:MM:SS.mmm] [TAG] [ACTOR] <Nội dung chi tiết>
```

### Danh mục TAG:
- `[SYS_START]`: Khởi động emulator, thông tin cấu hình phần cứng/phần mềm.
- `[SYS_EXIT]`: Kết thúc phiên chạy emulator (lý do thoát sạch hoặc lỗi).
- `[GAME_LOAD]`: Bắt đầu nạp file JAR (kèm đường dẫn, dung lượng, MIDlet name).
- `[GAME_START]`: MIDlet chính thức khởi chạy (gọi `startApp()`).
- `[GAME_SWITCH]`: Chuyển đổi giữa các game chạy song song.
- `[GAME_PAUSE]`: Tạm dừng game (gọi `pauseApp()` hoặc pause audio).
- `[GAME_RESUME]`: Tiếp tục game (gọi `startApp()` hoặc resume audio).
- `[GAME_RESTART]`: Khởi động lại game trong session hiện tại.
- `[GAME_CLOSE]`: Đóng một session game cụ thể.
- `[GAME_DESTROY]`: Game tự hủy hoặc kết thúc qua `notifyDestroyed()`.
- `[GAME_RENAME]`: Đổi tên file JAR (kèm tên cũ và tên mới).
- `[GAME_MOVE]`: Di chuyển file JAR sang thư mục khác.
- `[GAME_DELETE]`: Xóa file JAR và dữ liệu cache liên quan.
- `[MENU_EVENT]`: Mở menu, đóng menu, thay đổi cài đặt (độ phân giải, xoay, tốc độ, phím...).
- `[CRASH_ERROR]`: Lỗi sập hệ thống (SIGSEGV, SIGABRT, Uncaught Exception, Broken Pipe) kèm Callstack/Traceback.
- `[WARN]`: Cảnh báo tài nguyên hoặc tương thích không nghiêm trọng.

---

## 4. Cơ chế Quản lý & Giới hạn dung lượng Log
- Thư mục: `/opt/muos/share/emulator/freej2me/logs/`.
- Khi khởi động, hàm quản lý file log sẽ quét thư mục `logs/`. Nếu số lượng file `.log` vượt quá 30, các file cũ nhất theo thời gian tạo sẽ tự động bị xóa.
