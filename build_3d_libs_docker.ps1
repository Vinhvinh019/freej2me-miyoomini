$ErrorActionPreference = "Stop"
$env:PATH = "C:\Program Files\Docker\Docker\resources\bin;" + $env:PATH

$RepoDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$NativeDir = Join-Path $RepoDir "cpp\native"

$BuildCmd = @'
set -eu
SDK=/cache/linux-arm64/sdk
CXX="$SDK/bin/c++"
CC="$SDK/bin/cc"
SYSINC="$SDK/sysroot/usr/include"
SYSLIB="$SDK/sysroot/usr/lib/aarch64-linux-gnu"

mkdir -p /tmp/build3d

echo "=== Building libmicro3d.so (ARM64 C++20 + GLES 3.2 + NEON) ==="
"$CXX" -std=c++20 -O3 -fPIC -fno-strict-aliasing -DEGL_NO_X11 -DMESA_EGL_NO_X11_HEADERS \
  -I/native/micro3d/inc -I/native/include -I/native/include/linux \
  -I"$SYSINC" \
  -c /native/micro3d/src/utils.cpp -o /tmp/build3d/micro3d_utils.o

"$CXX" -shared -o /out/libmicro3d.so /tmp/build3d/micro3d_utils.o \
  -L"$SYSLIB" -lEGL -lGLESv2

echo "=== Building libm3g.so (ARM64 + Single-pass ReadPixels + NEON) ==="
M3G_FLAGS="-DM3G_TARGET_GENERIC -DM3G_GL_ES_1_1 -DEGL_NO_X11 -DMESA_EGL_NO_X11_HEADERS -fPIC -O3 -fno-strict-aliasing -Wno-int-conversion -Wno-implicit-function-declaration -I/native/m3g/inc -I/native/include -I/native/include/linux -I$SYSINC -I$SDK/prefix/include"

"$CXX" $M3G_FLAGS -c /native/m3g/CSynchronization.cpp -o /tmp/build3d/CSynchronization.o
"$CXX" $M3G_FLAGS -c /native/m3g/m3g_android_java_api.cpp -o /tmp/build3d/m3g_android_java_api.o
"$CXX" $M3G_FLAGS -c /native/m3g/src/m3g_android.cpp -o /tmp/build3d/m3g_android.o
"$CXX" $M3G_FLAGS -c /native/m3g/src/m3g_android_gl.cpp -o /tmp/build3d/m3g_android_gl.o
"$CC"  $M3G_FLAGS -c /native/m3g/src/m3g_core.c -o /tmp/build3d/m3g_core.o

"$CXX" -shared -o /out/libm3g.so \
  /tmp/build3d/CSynchronization.o \
  /tmp/build3d/m3g_android_java_api.o \
  /tmp/build3d/m3g_android.o \
  /tmp/build3d/m3g_android_gl.o \
  /tmp/build3d/m3g_core.o \
  -L"$SDK/prefix/lib" -L"$SYSLIB" -Wl,--allow-shlib-undefined -lz -lEGL

"$SDK/bin/llvm-strip" /out/libmicro3d.so /out/libm3g.so 2>/dev/null || llvm-strip-19 /out/libmicro3d.so /out/libm3g.so 2>/dev/null || true
ls -lh /out/libmicro3d.so /out/libm3g.so
readelf -d /out/libmicro3d.so | grep NEEDED
readelf -d /out/libm3g.so | grep NEEDED
'@ -replace "`r`n", "`n"

$BuildCmd | docker run --rm -i `
  -v "${NativeDir}:/native:ro" `
  -v "${RepoDir}:/out" `
  -v "pmjs-arm64-cache:/cache:ro" `
  pmjs-build-environment sh -c "tr -d '\r' | sh -e"

if ($LASTEXITCODE -ne 0) { throw "Docker ARM64 build of 3D native libs failed with exit code $LASTEXITCODE" }
Copy-Item -Force (Join-Path $RepoDir "libmicro3d.so") (Join-Path $NativeDir "libmicro3d.so")
Copy-Item -Force (Join-Path $RepoDir "libm3g.so") (Join-Path $NativeDir "libm3g.so")
Write-Host "Built ARM64 libmicro3d.so and libm3g.so successfully!"
