param(
  [string]$HostIp = "192.168.1.26",
  [string]$FallbackHostIp = "100.122.221.87",
  [string]$User = "root",
  [string]$Password = "root",
  [string]$RemoteDir = "/opt/muos/share/emulator/freej2me",
  [switch]$OnlyCore
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$AskPass = Join-Path $env:TEMP "freej2me_deploy_askpass.bat"

$SdlBin = Join-Path $RepoRoot "sdl_interface"
$JarBin = Join-Path $RepoRoot "build\freej2me-sdl.jar"
$Micro3dLib = Join-Path $RepoRoot "libmicro3d.so"
$M3gLib = Join-Path $RepoRoot "libm3g.so"
$SimpleFsh = Join-Path $RepoRoot "shaders\simple.fsh"

if (!(Test-Path $SdlBin)) { throw "Missing $SdlBin - run build_rg35xxh_docker.ps1 first." }
if (!(Test-Path $JarBin)) { throw "Missing $JarBin - run ant first." }

$UploadFiles = @($SdlBin, $JarBin)
if (!$OnlyCore) {
  if (Test-Path $Micro3dLib) { $UploadFiles += $Micro3dLib }
  if (Test-Path $M3gLib)     { $UploadFiles += $M3gLib }
  if (Test-Path $SimpleFsh)  { $UploadFiles += $SimpleFsh }
}

if (!(Test-NetConnection -ComputerName $HostIp -Port 22 -InformationLevel Quiet -WarningAction SilentlyContinue)) {
  if ($FallbackHostIp -and $FallbackHostIp -ne $HostIp) {
    Write-Host "$HostIp unreachable, switching to fallback $FallbackHostIp ..."
    $HostIp = $FallbackHostIp
  }
}

try {
  Set-Content -Path $AskPass -Value "@echo $Password" -Encoding ASCII
  $env:SSH_ASKPASS = $AskPass
  $env:SSH_ASKPASS_REQUIRE = "force"
  $env:DISPLAY = "1"

  Write-Host "Uploading FreeJ2ME binaries to ${User}@${HostIp}:/tmp/ ..."
  scp.exe -C -o StrictHostKeyChecking=no -o ConnectTimeout=10 -o ServerAliveInterval=5 @UploadFiles "${User}@${HostIp}:/tmp/"
  if ($LASTEXITCODE -ne 0) { throw "scp failed with exit code $LASTEXITCODE" }

  Write-Host "Installing into $RemoteDir and verifying dynamic links on RG35XXH ..."
  $RemoteScript = @"
set -e
mkdir -p "$RemoteDir/shaders"
for f in sdl_interface freej2me-sdl.jar libmicro3d.so libm3g.so; do
  if [ -f "/tmp/`$f" ]; then
    if [ -f "$RemoteDir/`$f" ] && [ ! -f "$RemoteDir/`$f.bak" ]; then
      cp -f "$RemoteDir/`$f" "$RemoteDir/`$f.bak"
    fi
    mv -f "/tmp/`$f" "$RemoteDir/`$f"
  fi
done
if [ -f "/tmp/simple.fsh" ]; then
  if [ -f "$RemoteDir/shaders/simple.fsh" ] && [ ! -f "$RemoteDir/shaders/simple.fsh.bak" ]; then
    cp -f "$RemoteDir/shaders/simple.fsh" "$RemoteDir/shaders/simple.fsh.bak"
  fi
  mv -f "/tmp/simple.fsh" "$RemoteDir/shaders/simple.fsh"
  sed -i 's/\r$//' "$RemoteDir/shaders/simple.fsh"
fi
chmod +x "$RemoteDir/sdl_interface" "$RemoteDir/libmicro3d.so" "$RemoteDir/libm3g.so" 2>/dev/null || true
ls -lh "$RemoteDir/sdl_interface" "$RemoteDir/freej2me-sdl.jar" "$RemoteDir/libmicro3d.so" "$RemoteDir/libm3g.so" "$RemoteDir/shaders/simple.fsh"
echo "--- ldd libmicro3d.so ---"
ldd "$RemoteDir/libmicro3d.so" 2>&1 || true
echo "--- ldd libm3g.so ---"
ldd "$RemoteDir/libm3g.so" 2>&1 || true
"@ -replace "`r`n", "`n"

  ssh.exe -o StrictHostKeyChecking=no "${User}@${HostIp}" $RemoteScript
  if ($LASTEXITCODE -ne 0) { throw "ssh install failed with exit code $LASTEXITCODE" }

  Write-Host "Deployed FreeJ2ME Level 1 + Level 2 to RG35XXH successfully!"
} finally {
  if (Test-Path $AskPass) { Remove-Item -Force $AskPass }
}
