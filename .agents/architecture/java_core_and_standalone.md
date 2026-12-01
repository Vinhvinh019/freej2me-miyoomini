# Kiến trúc & Mô tả: Java Core, Runtime & Chế độ Chạy Standalone

Tài liệu này mô tả chi tiết toàn bộ kiến trúc máy ảo Java ME runtime (`src/`), các hệ thống con bên trong JVM, và cơ chế thực thi độc lập (Standalone Execution) so với chế độ điều phối qua Frontend Native (`sdl_interface`).

---

## 1. Kiến trúc Standalone vs Frontend-driven

```
┌────────────────────────────────────────────────────────┐
│                   MÔ HÌNH THỰC THI                     │
└────────────────────────────────────────────────────────┘

 [1] CHẾ ĐỘ STANDALONE JAVA           [2] CHẾ ĐỘ FRONTEND-DRIVEN (DỰ ÁN HIỆN TẠI)
 (Chạy trực tiếp JVM dòng lệnh)       (Khởi động C++ Native trước, Java chạy nền)
 ┌───────────────────────────┐        ┌───────────────────────────┐
 │   java -jar freej2me.jar  │        │       sdl_interface       │
 │   game.jar 240 320 100    │        │  (C++ SDL2 / Framebuffer) │
 └─────────────┬─────────────┘        └─────────────┬─────────────┘
               │                                    │  Khởi tạo IPC Pipes
               ▼                                    ▼  và spawn tiến trình Java
 ┌───────────────────────────┐        ┌───────────────────────────┐
 │  Anbu.java (Main Entry)   │        │    Anbu.java (Backend)    │
 │  Tự tạo màn hình & vòng lặp│       │    Đọc opcode IPC, render │
 └───────────────────────────┘        │    frame sang SDL buffer  │
                                      └───────────────────────────┘
```

### 1.1. Chế độ Standalone (Chạy độc lập qua Java CLI)
- Chạy trực tiếp qua JRE/JDK mà không cần frontend C++ quản lý:
  ```bash
  export JAVA_TOOL_OPTIONS='-Xverify:none -Djava.util.prefs.systemRoot=./.java -Djava.util.prefs.userRoot=./.java/.userPrefs -Djava.library.path=./'
  java -jar freej2me-sdl.jar /path/to/game.jar 240 320 100
  ```
  - `240 320`: Độ phân giải màn hình mong muốn (Width Height).
  - `100`: Mức âm lượng khởi tạo (0-100%).
  - Tham số `-Xverify:none`: Bỏ qua bước kiểm tra bytecode gắt gao của Java hiện đại đối với các class J2ME cũ.
  - `-Djava.library.path=./`: Chỉ định đường dẫn nạp các thư viện native JNI (`libaudio.so`, `libm3g.so`, `libmicro3d.so`).

### 1.2. Chế độ Frontend-driven (Chuẩn trên thiết bị RG35XX H / muOS)
- `sdl_interface` (C++) đóng vai trò Master process:
  - Khởi tạo màn hình SDL2, âm thanh `SDL2_mixer`, quản lý Game Browser (danh sách game), System Menu và HUD.
  - Tự động spawn JVM `java -jar freej2me-sdl.jar` trong background và thiết lập 2 kênh pipe IPC:
    - Kênh điều khiển: Gửi các mã opcode `0x01` đến `0x1A`.
    - Kênh dữ liệu: Truyền pixel frame, âm thanh và trạng thái bộ nhớ.
  - Khi người dùng thoát game hoặc đổi game, `sdl_interface` tạm dừng hoặc hủy session Java một cách an toàn mà không làm treo hệ điều hành muOS.

---

## 2. Các Phân hệ Cốt lõi của Java Core (`src/`)

### 2.1. Lớp Điều phối Trung tâm: `org.recompile.freej2me.Anbu`
- **Entry point**: Điểm vào thực thi (`main(String[] args)`).
- **Vòng lặp IPC (IPC Command Listener)**:
  - Chạy trên một luồng nền riêng biệt để liên tục lắng nghe opcode từ C++:
    - `0x14`: Nạp bản sao lưu RMS backup.
    - `0x16`: `CMD_CHEAT_GET_FIELDS` $\rightarrow$ Kích hoạt `exploreObject` để quét toàn bộ biến RAM.
    - `0x17`: `CMD_CHEAT_SET_FIELD` $\rightarrow$ Kích hoạt `setCheatField` để ghi giá trị mới vào RAM game.
    - `0x18`: `CMD_RMS_CHEAT_GET_RECORDS` $\rightarrow$ Trích xuất cấu trúc bản ghi RecordStore.
    - `0x19`: `CMD_RMS_CHEAT_SET_RECORD` $\rightarrow$ Cập nhật bản ghi RecordStore.
- **Xử lý Frame Repaint & Đồng bộ**:
  - Khi Canvas gọi `repaint()`, Anbu đẩy bộ đệm pixel sang shared memory / pipe để `sdl_interface` render lên màn hình thiết bị với tốc độ 60 FPS.

### 2.2. Trình nạp MIDlet & Bộ chuyển đổi Bytecode: `org.recompile.mobile.MIDletLoader`
- **Giải nén & Đọc Manifest**: Đọc `META-INF/MANIFEST.MF` để lấy `MIDlet-1`, icon, cấu hình khởi động.
- **Hỗ trợ giải mã ZipCrypto**: Tự động giải mã các file JAR bị mã hóa ZipCrypto trước khi nạp class.
- **Biến đổi Bytecode thích ứng (ASM Adapter)**:
  - Thay thế các lời gọi API hệ thống không tương thích bằng các lớp giả lập của FreeJ2ME.
  - Sửa đổi các phương thức đồ họa hoặc âm thanh độc quyền (Nokia UI, Siemens, Motorola) về chuẩn chung.

### 2.3. Hệ thống Giao diện & Đồ họa: `javax.microedition.lcdui.*`
- **`Canvas` / `GameCanvas`**: Quản lý bề mặt vẽ chính của game (vẽ trực tiếp hoặc đệm đôi Double Buffering).
- **`Graphics`**: Hiện thực đầy đủ các hàm vẽ 2D: `drawImage`, `drawString`, `drawRegion`, `drawRGB`, `setClip`.
- **`Display` & `Displayable`**: Quản lý trạng thái hiển thị hiện tại (`getCurrent()`), chuyển đổi giữa Canvas và Form.
- **`Form`, `Item`, `ChoiceGroup`, `TextField`**: Bộ điều khiển giao diện biểu mẫu chuẩn của J2ME.

### 2.4. Hệ thống Lưu trữ Dữ liệu: `AndroidRecordStoreManager.java`
- Hiện thực hóa chuẩn JSR-30 (Record Management System - RMS).
- Dữ liệu được lưu trữ dạng tệp trên thư mục `rms/` hoặc thẻ nhớ.
- Hỗ trợ đầy đủ các thao tác: `openRecordStore`, `closeRecordStore`, `addRecord`, `setRecord`, `getRecord`, `enumerateRecords`.
- Tích hợp hook trực tiếp cho hệ thống **RMS Cheat Engine** và **RMS Backup & Restore**.

### 2.5. Hỗ trợ Đồ họa 3D (M3G & Mascot Capsule v3)
- **M3G (JSR-184)**: Thư mục `javax.microedition.m3g.*`, chuyển lời gọi qua JNI vào `libm3g.so` (OpenGL ES 1.1).
- **Micro3D v3**: Thư mục `com.mascotcapsule.micro3d.v3.*`, chuyển lời gọi qua JNI vào `libmicro3d.so` (OpenGL ES 2.0).

### 2.6. Bàn phím Ảo Java: `org.recompile.freej2me.VirtualKeyboard`
- Khi game mở một hộp thoại nhập văn bản (`TextBox` hoặc `TextField`), module này sẽ kích hoạt giao diện nhập ký tự ảo, nhận phím D-Pad và nút chọn từ người dùng để chèn text vào trường dữ liệu.
