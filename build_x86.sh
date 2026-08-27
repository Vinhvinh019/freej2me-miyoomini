#!/bin/bash
set -e

# Thư mục gốc chứa script
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" 2>/dev/null && pwd)"

CXX="g++"
CC="gcc"

if ! command -v $CXX >/dev/null 2>&1; then
    echo "[ERROR] Không tìm thấy g++. Vui lòng cài đặt build-essential (sudo apt install build-essential)."
    exit 1
fi

echo "=================================================="
echo "  Build FreeJ2ME cho x86 (Linux / PC)"
echo "  Compiler: $CXX"
echo "=================================================="
echo ""

# Hỏi y/n 1 lần duy nhất cho cả 3 thư viện phụ (libaudio, libm3g, libmicro3d)
read -p "Bạn có muốn build thêm 3 thư viện (libaudio, libm3g, libmicro3d)? [y/N]: " build_libs

# 1. sdl_interface luôn luôn được build
echo ""
echo "=== [1/2] Building sdl_interface (x86) ==="
cd "$SCRIPT_DIR/cpp/sdl2"
$CXX -std=c++14 -DHAS_SDL_TTF=1 -O3 rg35xxH.cpp sdl2_core.cpp cJSON.c -o sdl_interface -lSDL2 -lSDL2_ttf -lpthread
cp -f sdl_interface "$SCRIPT_DIR/sdl_interface"
[ -f loading.bmp ] && cp -f loading.bmp "$SCRIPT_DIR/loading.bmp"
echo "[+] Ghi file output: $SCRIPT_DIR/sdl_interface, loading.bmp"

# 2. Build 3 thư viện phụ nếu trả lời y/Y
case "$build_libs" in
    [yY][eE][sS]|[yY])
        echo ""
        echo "=== [2/2] Building libaudio, libm3g, libmicro3d (x86) ==="
        cd "$SCRIPT_DIR/cpp/native"
        
        # Kiểm tra thư viện SDL2_mixer
        if ! pkg-config --exists SDL2_mixer 2>/dev/null; then
            echo "[LƯU Ý] Thiếu thư viện SDL2_mixer trên hệ thống."
            echo "Nếu gặp lỗi build, chạy lệnh sau trong WSL/Ubuntu để cài đủ thư viện:"
            echo "  sudo apt update && sudo apt install -y --no-install-recommends libsdl2-mixer-dev libgles2-mesa-dev libegl1-mesa-dev zlib1g-dev"
            echo "--------------------------------------------------"
        fi

        echo "--> Building libaudio.so..."
        make -f Makefile.sdlmixer.x64 clean >/dev/null 2>&1 || true
        make -f Makefile.sdlmixer.x64 CPP_COMPILER="$CXX" C_COMPILER="$CC"
        cp -f libaudio.so "$SCRIPT_DIR/libaudio.so"
        
        echo "--> Building libm3g.so..."
        make -f Makefile.m3g.x64 clean >/dev/null 2>&1 || true
        make -f Makefile.m3g.x64 CPP_COMPILER="$CXX" C_COMPILER="$CC"
        cp -f libm3g.so "$SCRIPT_DIR/libm3g.so"
        
        echo "--> Building libmicro3d.so..."
        make -f Makefile.micro3d.x64 clean >/dev/null 2>&1 || true
        make -f Makefile.micro3d.x64 CPP_COMPILER="$CXX" C_COMPILER="$CC"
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
echo "  Hoàn tất build cho x86!"
echo "=================================================="
