$ErrorActionPreference = "Stop"
$env:PATH = "C:\Program Files\Docker\Docker\resources\bin;" + $env:PATH

$RepoDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$SrcDir = Join-Path $RepoDir "cpp\sdl2"

$BuildCmd = @'
set -eu
SDK=/cache/linux-arm64/sdk
mkdir -p /tmp/ttf_inc/SDL2
cat > /tmp/ttf_inc/SDL2/SDL_ttf.h << 'EOF'
#ifndef SDL_TTF_COMPAT_H
#define SDL_TTF_COMPAT_H
#include <SDL2/SDL.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct _TTF_Font TTF_Font;
int TTF_Init(void);
void TTF_Quit(void);
TTF_Font* TTF_OpenFont(const char *file, int ptsize);
void TTF_CloseFont(TTF_Font *font);
int TTF_SizeUTF8(TTF_Font *font, const char *text, int *w, int *h);
SDL_Surface* TTF_RenderUTF8_Blended(TTF_Font *font, const char *text, SDL_Color fg);
#ifdef __cplusplus
}
#endif
#endif
EOF

"$SDK/bin/c++" -std=c++20 -O3 -DHAS_SDL_TTF=1 \
  -I/src \
  -I/tmp/ttf_inc \
  -I"$SDK/prefix/include" \
  -I"$SDK/sysroot/usr/include" \
  /src/rg35xxH.cpp /src/sdl2_core.cpp \
  -L"$SDK/prefix/lib" \
  -L"$SDK/sysroot/usr/lib/aarch64-linux-gnu" \
  -L/src/lib_arm64 \
  -Wl,-rpath,'$ORIGIN:$ORIGIN/lib_arm64:/opt/muos/share/emulator/freej2me' \
  -Wl,--allow-shlib-undefined \
  -lSDL2 /src/lib_arm64/libSDL2_ttf-2.0.so.0.2200.0 -lEGL -lGLESv2 -lpthread \
  -o /out/sdl_interface

"$SDK/bin/llvm-strip" /out/sdl_interface 2>/dev/null || llvm-strip-19 /out/sdl_interface 2>/dev/null || true
ls -lh /out/sdl_interface
'@ -replace "`r`n", "`n"

$BuildCmd | docker run --rm -i `
  -v "${SrcDir}:/src:ro" `
  -v "${RepoDir}:/out" `
  -v "pmjs-arm64-cache:/cache:ro" `
  pmjs-build-environment sh -c "tr -d '\r' | sh -e"

if ($LASTEXITCODE -ne 0) { throw "Docker ARM64 build of sdl_interface failed with exit code $LASTEXITCODE" }
Copy-Item -Force (Join-Path $RepoDir "sdl_interface") (Join-Path $SrcDir "sdl_interface")
Copy-Item -Force (Join-Path $RepoDir "sdl_interface") (Join-Path $SrcDir "sdl_interface_rg35xxH")
Write-Host "Built ARM64 C++20 + OpenGL ES 3.2 sdl_interface successfully!"
