#!/bin/bash
set -e

# Thư mục gốc chứa script
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" 2>/dev/null && pwd)"

# Thêm SDK buildroot vào PATH nếu tồn tại
if [ -d "$HOME/x-tools/aarch64-buildroot-linux-gnu_sdk-buildroot/bin" ]; then
    export PATH="$HOME/x-tools/aarch64-buildroot-linux-gnu_sdk-buildroot/bin:$PATH"
fi

# Tự động tìm ARM64 cross-compiler
if command -v aarch64-buildroot-linux-gnu-g++ >/dev/null 2>&1; then
    CXX="aarch64-buildroot-linux-gnu-g++"
    CC="aarch64-buildroot-linux-gnu-gcc"
elif command -v aarch64-linux-gnu-g++ >/dev/null 2>&1; then
    CXX="aarch64-linux-gnu-g++"
    CC="aarch64-linux-gnu-gcc"
elif command -v aarch64-none-linux-gnu-g++ >/dev/null 2>&1; then
    CXX="aarch64-none-linux-gnu-g++"
    CC="aarch64-none-linux-gnu-gcc"
else
    echo "[ERROR] Không tìm thấy ARM64 cross-compiler (aarch64-buildroot-linux-gnu-g++ hoặc aarch64-linux-gnu-g++)."
    echo "Vui lòng kiểm tra môi trường hoặc tham khảo README_BUILD_RG35XXH.md."
    exit 1
fi

echo "=================================================="
echo "  Build FreeJ2ME cho RG35XXH (ARM64 / aarch64)"
echo "  Compiler: $CXX"
echo "=================================================="
echo ""

# Hỏi y/n 1 lần duy nhất cho cả 3 thư viện phụ (libaudio, libm3g, libmicro3d)
read -p "Bạn có muốn build thêm 3 thư viện (libaudio, libm3g, libmicro3d)? [y/N]: " build_libs

# 1. sdl_interface luôn luôn được build
echo ""
echo "=== [1/2] Building sdl_interface (RG35XXH) ==="
cd "$SCRIPT_DIR/cpp/sdl2"
$CXX -std=c++14 -DHAS_SDL_TTF=1 -O3 rg35xxH.cpp sdl2_core.cpp cJSON.c -o sdl_interface -lSDL2 -lSDL2_ttf -lSDL2_mixer -lEGL -lGLESv1_CM -lGLESv2 -lpthread
cp -f sdl_interface "$SCRIPT_DIR/sdl_interface"
echo "[+] Ghi file output: $SCRIPT_DIR/sdl_interface"

# 2. Build 3 thư viện phụ nếu trả lời y/Y
case "$build_libs" in
    [yY][eE][sS]|[yY])
        echo ""
        echo "=== [2/2] Building libaudio, libm3g, libmicro3d (RG35XXH) ==="
        cd "$SCRIPT_DIR/cpp/native"
        
        echo "--> Building libaudio.so..."
        make -f Makefile.sdlmixer.arm64 clean >/dev/null 2>&1 || true
        make -f Makefile.sdlmixer.arm64 CPP_COMPILER="$CXX" C_COMPILER="$CC"
        cp -f libaudio.so "$SCRIPT_DIR/libaudio.so"
        
        echo "--> Building libm3g.so..."
        make -f Makefile.m3g.arm64 clean >/dev/null 2>&1 || true
        make -f Makefile.m3g.arm64 CPP_COMPILER="$CXX" C_COMPILER="$CC"
        cp -f libm3g.so "$SCRIPT_DIR/libm3g.so"
        
        echo "--> Building libmicro3d.so..."
        make -f Makefile.micro3d.arm64 clean >/dev/null 2>&1 || true
        make -f Makefile.micro3d.arm64 CPP_COMPILER="$CXX" C_COMPILER="$CC"
        cp -f libmicro3d.so "$SCRIPT_DIR/libmicro3d.so"
        
        echo "[+] Build thành công: libaudio.so, libm3g.so, libmicro3d.so"
        ;;
    *)
        echo ""
        echo "[-] Bỏ qua build các thư viện phụ (libaudio, libm3g, libmicro3d)."
        ;;
esac

echo ""
echo "=================================================="
echo "  Hoàn tất build cho RG35XXH!"
echo "=================================================="

# 3. Hỏi sao chép file sang thiết bị RG35XXH qua SCP
DEST_IP="192.168.1.26"
DEST_USER="root"
DEST_PATH="/opt/muos/share/emulator/freej2me/"
DEST_PASS="root"

echo ""
read -p "Bạn có muốn sao chép các file vừa build sang RG35XXH ($DEST_USER@$DEST_IP:$DEST_PATH)? [y/N]: " copy_choice

case "$copy_choice" in
    [yY][eE][sS]|[yY])
        echo ""
        echo "=== Sao chép file sang thiết bị ($DEST_IP)... ==="
        FILES_TO_COPY="$SCRIPT_DIR/sdl_interface"
        
        # Thêm các file .so nếu vừa build
        case "$build_libs" in
            [yY][eE][sS]|[yY])
                [ -f "$SCRIPT_DIR/libaudio.so" ] && FILES_TO_COPY="$FILES_TO_COPY $SCRIPT_DIR/libaudio.so"
                [ -f "$SCRIPT_DIR/libm3g.so" ] && FILES_TO_COPY="$FILES_TO_COPY $SCRIPT_DIR/libm3g.so"
                [ -f "$SCRIPT_DIR/libmicro3d.so" ] && FILES_TO_COPY="$FILES_TO_COPY $SCRIPT_DIR/libmicro3d.so"
                ;;
        esac

        if command -v sshpass >/dev/null 2>&1; then
            sshpass -p "$DEST_PASS" scp $FILES_TO_COPY $DEST_USER@$DEST_IP:$DEST_PATH
        else
            echo "[LƯU Ý] Chưa cài sshpass (có thể cài bằng 'sudo apt install sshpass')."
            echo "Vui lòng nhập mật khẩu '$DEST_PASS' nếu được hỏi bên dưới:"
            scp $FILES_TO_COPY $DEST_USER@$DEST_IP:$DEST_PATH
        fi

        echo "[+] Đã sao chép hoàn tất sang $DEST_IP:$DEST_PATH!"
        ;;
    *)
        echo "[-] Bỏ qua sao chép sang thiết bị."
        ;;
esac

