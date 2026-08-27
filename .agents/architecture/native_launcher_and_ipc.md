# Native Launcher & Inter-Process Communication (IPC) Architecture

## 1. Overview
Previously, `freej2me` was launched via `java -jar freej2me-sdl.jar ...`. On embedded ARM devices (e.g., Anbernic RG35XX-H, Miyoo Mini), OpenJDK 17 cold boot takes ~3.0 - 3.5s before `Anbu.main` can spawn `sdl_interface`, leaving the screen blank/black during that time.

To achieve instantaneous visual feedback (< 0.1s), `sdl_interface` can act as the **Native Launcher (Parent Process)**:
1. `sdl_interface` starts immediately in native C++ (< 50ms), initializes SDL2, and renders `loading.bmp` to the display.
2. `sdl_interface` spawns `java -jar freej2me-sdl.jar` with optimized JVM flags (`-XX:TieredStopAtLevel=1 -Xverify:none`) in the background via anonymous Unix pipes.
3. While the user is already seeing `loading.bmp`, Java initializes in parallel.
4. When Java renders the first game frame, it flows through the pipe and seamlessly replaces `loading.bmp` with the active game canvas.

## 2. Process & Pipe Architecture

```
[User / OS Launcher]
         │
         ▼ (Executes in < 50ms)
┌─────────────────────────────────────────────────────────────┐
│                    sdl_interface (C++)                       │
│  - Initializes SDL Video & Joystick                         │
│  - Renders loading.bmp immediately                          │
│  - Creates pipes: pipe_in (keys), pipe_out (video frames)   │
│  - Spawns Java child process                                │
└──────────────┬───────────────────────────────▲──────────────┘
               │ (Key events via pipe_in)      │ (Video frames via pipe_out)
               ▼                               │
┌──────────────────────────────────────────────┴──────────────┐
│                    freej2me-sdl.jar (Java)                  │
│  - Detects FREEJ2ME_EMBEDDED=1                              │
│  - Bypasses ProcessBuilder, connects directly to StdIO      │
│  - Loads & runs MIDlet                                      │
└─────────────────────────────────────────────────────────────┘
```

## 3. Strict Native Launcher Enforcement
- `sdl_interface` là **điểm khởi chạy duy nhất** được hỗ trợ.
- `freej2me-sdl.jar` kiểm tra biến môi trường `FREEJ2ME_EMBEDDED=1`. Nếu ai đó cố chạy trực tiếp `java -jar freej2me-sdl.jar`, hệ thống sẽ từ chối và thoát ngay lập tức với thông báo lỗi.
- Toàn bộ mã cũ về `ProcessBuilder` trong Java đã được loại bỏ hoàn toàn, đảm bảo tinh gọn và không thể bị lạm dụng.
