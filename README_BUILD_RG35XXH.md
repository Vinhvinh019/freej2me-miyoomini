# Hướng dẫn build `sdl_interface` và `freej2me-sdl.jar` cho muOS (RG35XX-H)

Tổng quan nhanh
- Mục tiêu: biên dịch `sdl_interface` (binary ARM64) và `freej2me-sdl.jar`, rồi đưa sang Anbernic RG35XX‑H (muOS).
- Phương pháp khuyến nghị: dùng WSL2 (Ubuntu) trên Windows để cross‑compile sang aarch64 và để chạy Ant/JDK.

## 1) Chuẩn bị môi trường (WSL/Ubuntu)
- Cài WSL2 + Ubuntu từ Microsoft Store (Ubuntu 22.04/24.04).
- Mở WSL và cập nhật:
```bash
sudo apt update
sudo apt upgrade -y
```

## 2) Cài công cụ cần thiết
- JDK, Ant, Git (build jar); toolchain aarch64 và libs (cross compile):
```bash
sudo apt install -y openjdk-17-jdk ant git build-essential pkg-config
sudo dpkg --add-architecture arm64
```
- Tải file SDK 64-bit
```bash
wget https://github.com/knulli-cfw/toolchains/releases/download/rg35xx-plush-sdk-20240421/aarch64-buildroot-linux-gnu_sdk-buildroot.tar.gz
```
- Tạo thư mục đích và giải nén
```bash
mkdir -p ~/x-tools/
tar -zxvf aarch64-buildroot-linux-gnu_sdk-buildroot.tar.gz -C ~/x-tools/
```
- Di chuyển vào thư mục SDK vừa giải nén
```bash
cd ~/x-tools/aarch64-buildroot-linux-gnu_sdk-buildroot
```
- Chạy script định vị lại đường dẫn thư viện
```bash
./relocate-sdk.sh
```
- Lưu lệnh vào file ~/.bashrc để tiện sử dụng
```bash
echo 'export PATH=~/x-tools/aarch64-buildroot-linux-gnu_sdk-buildroot/bin:$PATH' >> ~/.bashrc
source ~/.bashrc
```
## 3) Lấy mã nguồn
```bash
git clone https://github.com/aweigit/freej2me-miyoomini.git
cd freej2me-miyoomini
```

## 4) Build `freej2me-sdl.jar` (Java/Ant)
```bash
ant
# Kết quả: build/freej2me-sdl.jar
ls -l build/freej2me-sdl.jar
```
Nếu thiếu thư viện khi `javac` chạy, kiểm tra thư mục `lib/` và `jlib/` trong repo; thêm các JAR cần thiết vào `lib/` rồi chạy lại `ant`.

## 5) Build `sdl_interface`
cd /mnt/d/testproject/freej2me-miyoomini/cpp/sdl2
aarch64-buildroot-linux-gnu-g++ -O3 rg35xxH.cpp cJSON.c -o sdl_interface -lSDL2 -lSDL2_mixer -lEGL -lGLESv1_CM -lGLESv2 -lpthread
  # các thư viên khác
  cd /mnt/d/testproject/freej2me-miyoomini/cpp/native
  make -f Makefile.sdlmixer.arm64
  make -f Makefile.m3g.arm64
  make -f Makefile.micro3d.arm64

## 6) Build libaudio.so
export PATH=~/x-tools/aarch64-buildroot-linux-gnu_sdk-buildroot/bin:$PATH
cd /mnt/d/GitHub/freej2me-miyoomini/cpp/native

export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig

aarch64-linux-gnu-g++ -std=c++11 -O3 -fPIC -fno-strict-aliasing \
  -march=armv8-a+crc -mtune=cortex-a53 \
  -I./sdlmixer -I./include -I./include/linux \
  -c sdlmixer/sdl_mixer_jni.cpp -o sdlmixer/sdl_mixer_jni.o \
  $(pkg-config --cflags sdl2 SDL2_mixer)

aarch64-linux-gnu-g++ -shared -o libaudio.so sdlmixer/sdl_mixer_jni.o \
  $(pkg-config --libs sdl2 SDL2_mixer)
  # các thư viện khác
  cd /mnt/d/GitHub/freej2me-miyoomini/cpp/n
## 6) Sửa APT sources nếu gặp lỗi 404 khi cài `:arm64`
- Sao lưu file nguồn hiện tại:
```bash
sudo cp /etc/apt/sources.list.d/ubuntu.sources /etc/apt/sources.list.d/ubuntu.sources.bak
```
- Ghi đè bằng nội dung phân tách `amd64` và `arm64` (dùng `ports.ubuntu.com` cho arm64):
```bash
sudo tee /etc/apt/sources.list.d/ubuntu.sources > /dev/null <<'EOF'
# amd64 (main archive)
Types: deb
URIs: http://archive.ubuntu.com/ubuntu
Suites: noble noble-updates noble-backports
Components: main restricted universe multiverse
Architectures: amd64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg

# arm64 (ports)
Types: deb
URIs: http://ports.ubuntu.com/ubuntu-ports
Suites: noble noble-updates noble-backports
Components: main restricted universe multiverse
Architectures: arm64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg

# security - amd64
Types: deb
URIs: http://security.ubuntu.com/ubuntu
Suites: noble-security
Components: main restricted universe multiverse
Architectures: amd64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg

# security - arm64
Types: deb
URIs: http://ports.ubuntu.com/ubuntu-ports
Suites: noble-security
Components: main restricted universe multiverse
Architectures: arm64
Signed-By: /usr/share/keyrings/ubuntu-archive-keyring.gpg
EOF

sudo apt clean
sudo rm -rf /var/lib/apt/lists/*
sudo apt update
```
Sau đó cài lại:
```bash
sudo apt install g++-aarch64-linux-gnu libsdl2-dev:arm64
```

## 8) Chuyển file giữa WSL (Ubuntu) và Windows
- Mở folder WSL trong Explorer:
```bash
explorer.exe .
```
- Hoặc copy vào ổ Windows:
```bash
cp ./sdl_interface /mnt/c/Users/<YourWindowsUser>/Downloads/
```
- Truy cập via `\\wsl$\Ubuntu\home\<user>\...` từ File Explorer trên Windows.

Nếu thiếu `.so` thì cài gói tương ứng trên thiết bị hoặc copy các `.so` ARM64 sang thư mục chạy và set `LD_LIBRARY_PATH=.`

## 12) Chạy `freej2me` với `sdl_interface`
- Đặt `sdl_interface` và `freej2me-sdl.jar` cùng thư mục trên thiết bị (hoặc trên máy chạy Java)
- Ví dụ chạy:
```bash
export JAVA_TOOL_OPTIONS='-Xverify:none -Djava.util.prefs.systemRoot=./.java -Djava.util.prefs.userRoot=./.java/.userPrefs -Djava.library.path=./'
java -jar freej2me-sdl.jar /path/to/game.jar 240 320 100
```

## 13) Các lệnh hữu ích tóm tắt
```bash
# xác nhận file
file sdl_interface
readelf -l sdl_interface | grep interpreter
readelf -d sdl_interface | grep NEEDED
# strip
aarch64-linux-gnu-strip sdl_interface
# cấp quyền
chmod +x sdl_interface
# copy qua ssh
scp sdl_interface user@DEVICE:/home/user/
# build jar
ant
```

## 14) Vấn đề thường gặp & cách xử lý nhanh
- `apt` báo 404 cho `:arm64` → sửa `ubuntu.sources` dùng `ports.ubuntu.com` (xem mục 6).
- `Permission denied` khi chạy → `chmod +x` hoặc copy sang `/tmp` nếu phân vùng `noexec`.
- Thiếu thư viện động → `ldd`/`readelf` kiểm tra, cài gói arm64 hoặc copy `.so` phù hợp.

---

Nếu bạn muốn, mình có thể:
- Viết script `build_arm64.sh` tự động hóa cross‑compile.
- Giúp bạn chạy `ant`/`g++` trên WSL và gửi file jar/binary (nếu bạn cho phép tải lên).

File hướng dẫn đã tạo: README_BUILD_RG35XXH.md
