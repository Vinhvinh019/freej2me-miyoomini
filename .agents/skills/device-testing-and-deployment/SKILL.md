---
name: device-testing-and-deployment
description: Hướng dẫn chi tiết quy trình kiểm thử, deploy, chụp ảnh màn hình, giả lập nút bấm và đo đạc hiệu năng trên thiết bị RG35XX H qua thư mục scratch.
---

# Quy Trình Kiểm Thử, Deploy & Chẩn Đoán Thiết Bị (Device Testing & Deployment)

Kỹ năng này hướng dẫn các Agent trong mọi phiên làm việc cách sử dụng các công cụ trong thư mục `scratch/` để build, deploy, giả lập điều khiển và đo đạc hiệu năng trên thiết bị cầm tay (**RG35XX H** / Anbernic chạy muOS).

---

## 1. Thông Số Kết Nối & Môi Trường

- **IP Thiết Bị**: `192.168.1.26` (User: `root`, Port SSH: 22)
- **Môi trường chạy**:
  - Biên dịch C++: WSL (Ubuntu/Debian) bằng `aarch64-linux-gnu-g++`
  - Biên dịch Java: Máy chủ Windows trực tiếp bằng lệnh `ant` (KHÔNG chạy qua WSL)
  - Deploy & Test script: WSL Python 3 (`python3 deploy_sdl_interface.py`, `python3 test_menu_button.py`, ...)

---

## 2. Quy Trình Build & Deploy Chuẩn (Standard Build & Deploy)

### Bước 1: Build Mã Nguồn
- **Khi chỉnh sửa file C++ (`cpp/sdl2/`)**:
  ```bash
  wsl bash -c "cd /mnt/d/GitHub/freej2me-miyoomini/cpp/sdl2 && aarch64-linux-gnu-g++ -std=c++14 -DHAS_SDL_TTF=1 -fPIC -O3 -fno-strict-aliasing -march=armv8-a+crc -mtune=cortex-a53 -L./lib_arm64 rg35xxH.cpp sdl2_core.cpp cJSON.c -lSDL2 -lSDL2_ttf -lpthread -o sdl_interface"
  ```
- **Khi chỉnh sửa file Java (`src/`)**:
  ```powershell
  ant
  ```

### Bước 2: Deploy Lên Thiết Bị
Chạy script tự động dừng tiến trình cũ, copy cả `sdl_interface` và `freej2me-sdl.jar` vào `/opt/muos/share/emulator/freej2me/`, sau đó so sánh mã **MD5 Checksum**:
```bash
wsl bash -c "cd /mnt/d/GitHub/freej2me-miyoomini/scratch && python3 deploy_sdl_interface.py"
```

---

## 3. Các Công Cụ Kiểm Thử & Chẩn Đoán Trong `scratch/`

### A. Kiểm tra & Giám sát (Diagnostics)
- `scratch/inspect_device.py`: Kiểm tra MD5 binary, danh sách tiến trình (`ps aux`), và file cấu hình trên máy.
- `scratch/find_sdl_interface.py`: Tìm đường dẫn cài đặt và PID của `sdl_interface`.
- `scratch/ssh_exec.py`: Thư viện thực thi lệnh shell từ xa qua SSH PTY.

### B. Giả lập phím bấm & Kiểm thử tự động (Input Automation)
- `scratch/inject_key.c` / `inject_key`: Gửi sự kiện phím Linux kernel uinput từ xa.
- `scratch/test_menu_button.py`: Giả lập bấm Hotkey/Menu để kiểm tra mở/đóng menu.
- `scratch/test_shoulders.py`: Kiểm tra các nút vai L1/R1/L2/R2.
- `scratch/listen_joy.cpp`: Giám sát sự kiện joystick vật lý.

### C. Chụp ảnh màn hình từ xa (Screen Capture)
- `scratch/capture_all_menus_clean.py`: Chụp ảnh các cấp menu trực tiếp từ framebuffer của máy RG35XX H.
- `scratch/test_screenshot.py`: Chụp nhanh 1 frame màn hình.

### D. Đo đạc & Benchmark hiệu năng (Profiling)
- `scratch/run_full_benchmark.py`: Benchmark FPS trung bình, Frame Time (ms), RAM và CPU usage.
- `scratch/probe_timing.cpp`: Đo thời gian render đồ họa C++.
- `scratch/probe_timing_audio.cpp`: Đo độ trễ audio buffer.
- `scratch/measure_java_frame.py`: Đo thời gian gửi frame qua pipe từ Java sang C++.
