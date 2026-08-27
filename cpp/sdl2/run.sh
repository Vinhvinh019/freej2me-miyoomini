# ===== Build cho rg35xxH (thiết bị chính) =====
# Cross-compile cho AArch64 (thiết bị thực):
aarch64-linux-gnu-g++ -std=c++14 -DHAS_SDL_TTF=1 -fPIC -O3 -fno-strict-aliasing -march=armv8-a+crc -mtune=cortex-a53 -L./lib_arm64 rg35xxH.cpp sdl2_core.cpp cJSON.c -lSDL2 -lSDL2_ttf -lpthread -o sdl_interface

# Build cho x86_64 Linux/WSL (test trên máy PC):
# g++ -std=c++14 -DHAS_SDL_TTF=1 -o sdl_interface_x86 rg35xxH.cpp sdl2_core.cpp cJSON.c -lSDL2 -lSDL2_ttf -lpthread


# ===== Các thiết bị khác (đã lỗi thời, không dùng) =====
# ubuntu.cpp              - Ubuntu/PC x86 (cũ)
# miyoomini.cpp           - Miyoo Mini ARM32 (cũ)
# rg28xx.cpp              - RG28XX ARM32 (cũ)
# gkdminiplus.cpp         - GKD Mini Plus AArch64 (cũ)
# rg35xxPlus.cpp          - RG35XX Plus (cũ)
# trimuiBrick.cpp         - Trimui Brick (cũ)
# sdl2_interface_general.cpp - General SDL2 (cũ)
