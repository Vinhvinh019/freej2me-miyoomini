# Kiến trúc & Quy trình: Hệ thống Build & Triển khai (Build & Deployment Pipeline)

Tài liệu này mô tả chi tiết toàn bộ kiến trúc, công cụ biên dịch, quy trình cross-compile và triển khai tự động giữa môi trường phát triển (Windows / WSL2) và thiết bị thực tế (Anbernic RG35XX H chạy muOS).

---

## 1. Tổng quan Kiến trúc Build

Hệ thống được chia thành 2 phần biên dịch độc lập:

```
[MÔI TRƯỜNG PHÁT TRIỂN]
       │
       ├── 1. Java Core (Host OS: Windows CMD/PowerShell)
       │      ant ──> javac (Java 17) + ASM bytecode tools
       │          └──> Đóng gói: build/freej2me-sdl.jar (Main: Anbu)
       │
       └── 2. Native C++ & JNI Shared Libs (WSL2 / Linux Ubuntu)
              ├── Render asset: loading.bmp -> loading_asset.h
              ├── Toolchain: aarch64-linux-gnu-g++ / buildroot SDK
              ├── Biên dịch C++: rg35xxH.cpp, sdl2_core.cpp -> sdl_interface
              └── Thư viện phụ: libaudio.so, libm3g.so, libmicro3d.so
       │
       └── 3. Deploy Tự động (Python / SSH / SCP qua scratch/deploy_sdl_interface.py)
              └──> Đồng bộ sang thiết bị RG35XX H (192.168.1.26)
                   Thư mục đích: /opt/muos/share/emulator/freej2me/
                   Xác thực: MD5 checksum song phương
```

---

## 2. Quy trình Biên dịch Java Core (`build.xml`)

### 2.1. Yêu cầu Môi trường
- **JDK**: OpenJDK 17 hoặc Oracle JDK 17 (cần cài đặt biến môi trường `JAVA_HOME` trên Windows host).
- **Apache Ant**: Phiên bản 1.10+.
- **Quy tắc quan trọng**: Chạy `ant` trực tiếp trên hệ điều hành host (Windows PowerShell/CMD), **không chạy qua WSL** để tránh xung đột đường dẫn và quyền file của JVM.

### 2.2. Cấu hình `build.xml`
- **Source/Target**: Java 17 (`source="17" target="17"`).
- **Classpath**: Quét các thư viện bổ trợ trong thư mục `lib/` (thư viện ASM hỗ trợ biến đổi bytecode thích ứng).
- **Output**:
  - Biên dịch class vào `build/classes/`.
  - Đóng gói file JAR thực thi: `build/freej2me-sdl.jar`.
  - Manifest Attribute: `Main-Class: org.recompile.freej2me.Anbu`.

---

## 3. Quy trình Biên dịch Native C++ & Thư viện Phụ (`build_rg35xxH.sh`)

### 3.1. Toolchain Cross-Compile ARM64 (AArch64)
- Hỗ trợ các trình biên dịch:
  - `aarch64-buildroot-linux-gnu-g++` (từ SDK Buildroot muOS RG35XX H).
  - `aarch64-linux-gnu-g++` (từ gói chuẩn Ubuntu: `gcc-aarch64-linux-gnu`, `g++-aarch64-linux-gnu`).
- **Cờ tối ưu hóa kiến trúc CPU Cortex-A53 (Allwinner H700 trên RG35XX H)**:
  `-std=c++14 -O3 -fPIC -fno-strict-aliasing -march=armv8-a+crc -mtune=cortex-a53`

### 3.2. Biên dịch Frontend Native `sdl_interface`
- **Mã nguồn**: `rg35xxH.cpp`, `sdl2_core.cpp` kết hợp các header module hóa:
  - `cheat_engine.h`: Quản lý bộ nhớ RAM, Calculator Modal 3x4, First/Next scan.
  - `rms_cheat_engine.h`: Quản lý đọc/ghi bản ghi RMS RecordStore.
  - `system_menu.h`: Giao diện hệ thống, điều hướng, popup và animation.
  - `virtual_keyboard.h`: Bàn phím ảo và chuột ảo trên màn hình.
  - `game_browser.h`: Trình duyệt file game, đọc metadata JAR/JAD.
  - `crash_logger.h`: Bắt lỗi crash và ghi log sự cố.
  - `ipc_protocol.h`: Bảng mã opcodes và cấu trúc IPC.
- **Thư viện liên kết (Linking)**:
  `-lSDL2 -lSDL2_ttf -lSDL2_mixer -lEGL -lGLESv1_CM -lGLESv2 -lpthread`
- **Tự động chuyển đổi Asset**:
  Script tự động đọc `loading.bmp` (230,454 bytes) và sinh ra mảng C byte trong `loading_asset.h` trước khi biên dịch C++.

### 3.3. Biên dịch 3 Thư viện JNI Chia sẻ (`.so`)
Nằm trong thư mục `cpp/native/`:
1. **`libaudio.so`** (`Makefile.sdlmixer.arm64`):
   - Cầu nối JNI giữa Java Sound Manager và `SDL2_mixer`.
   - Chịu trách nhiệm phát nhạc nền MIDI và âm thanh hiệu ứng WAV.
2. **`libm3g.so`** (`Makefile.m3g.arm64`):
   - Hiện thực hóa chuẩn JSR-184 (Mobile 3D Graphics API).
   - Kết nối với EGL và OpenGL ES 1.1 (`-lEGL -lGLESv1_CM`).
3. **`libmicro3d.so`** (`Makefile.micro3d.arm64`):
   - Hiện thực hóa engine 3D độc quyền Mascot Capsule v3.
   - Kết nối với EGL và OpenGL ES 2.0 (`-lEGL -lGLESv2`).

---

## 4. Quy trình Kiểm thử & Triển khai Tự động (`deploy_sdl_interface.py`)

- **Vị trí script**: `scratch/deploy_sdl_interface.py`.
- **Cơ chế hoạt động**:
  1. Tự động kiểm tra file asset `loading.bmp` và cập nhật `loading_asset.h`.
  2. Gọi `aarch64-linux-gnu-g++` biên dịch lại `sdl_interface` nếu có thay đổi.
  3. Dừng tiến trình `freej2me` hoặc `sdl_interface` đang chạy trên máy handheld qua SSH.
  4. Đẩy file binary mới (`sdl_interface`) và file jar (`freej2me-sdl.jar`) lên `/opt/muos/share/emulator/freej2me/`.
  5. Đọc và so sánh mã băm **MD5 checksum** từ thiết bị với file cục bộ.
  6. Nếu SCP lỗi, tự động kích hoạt cơ chế fallback truyền dữ liệu qua chuỗi Base64 qua SSH.
