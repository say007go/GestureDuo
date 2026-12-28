$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$clang = (Get-Command clang++ -ErrorAction SilentlyContinue)?.Source
if ($clang) {
  $bin = Split-Path $clang -Parent
} elseif ($env:LLVM_MINGW_BIN -and (Test-Path "$env:LLVM_MINGW_BIN\clang++.exe")) {
  $bin = $env:LLVM_MINGW_BIN
} elseif (Test-Path 'D:\Workspace\Others\llvm-mingw-20260602-ucrt-x86_64\bin\clang++.exe') {
  $bin = 'D:\Workspace\Others\llvm-mingw-20260602-ucrt-x86_64\bin'
} else {
  throw 'LLVM-MinGW not found. Add clang++ to PATH or set $env:LLVM_MINGW_BIN.'
}
New-Item -ItemType Directory -Force -Path checks, release | Out-Null
& "$bin\windres.exe" src/app.rc -O coff -o checks/app.o
if($LASTEXITCODE){throw 'resource'}
& "$bin\clang++.exe" -D_WIN32_WINNT=0x0A00 src/app.cpp checks/app.o -std=c++17 -Os -static -s -municode -mwindows -lhid -ld2d1 -ldwrite -lgdiplus -lgdi32 -lshlwapi -lshell32 -ldwmapi -lcomctl32 -lcomdlg32 -lole32 -loleaut32 -luuid -o checks/GestureDuo.exe
if($LASTEXITCODE){throw 'compile'}
$p=Start-Process "$PWD\checks\GestureDuo.exe" -WorkingDirectory "$PWD\checks" -ArgumentList '--test' -WindowStyle Hidden -PassThru -Wait
if($p.ExitCode){throw "test $($p.ExitCode)"}
$p=Start-Process "$PWD\checks\GestureDuo.exe" -WorkingDirectory "$PWD\checks" -ArgumentList '--smoke' -WindowStyle Hidden -PassThru -Wait
if($p.ExitCode){throw "smoke $($p.ExitCode)"}
$p=Start-Process "$PWD\checks\GestureDuo.exe" -WorkingDirectory "$PWD\checks" -ArgumentList '--smoke-background' -WindowStyle Hidden -PassThru
if(!$p.WaitForExit(8000)){throw 'Background smoke timeout'}
if($p.ExitCode){throw "Background smoke $($p.ExitCode)"}
Write-Output "Replay, UI, JSON, hook, tray, shortcut and background launch checks passed"
Add-Type -AssemblyName System.Drawing
$im=[Drawing.Image]::FromFile("$pwd\checks\settings.bmp")
$im.Save("$pwd\checks\settings.png",[Drawing.Imaging.ImageFormat]::Png);$im.Dispose()
$im=[Drawing.Image]::FromFile("$pwd\checks\corners.bmp")
$im.Save("$pwd\checks\corners.png",[Drawing.Imaging.ImageFormat]::Png);$im.Dispose()
foreach($name in 'corners-150','wheel-150','icons','icons-dark','presets','presets-dark','wheel','wheel-dark','panel','panel-dark','settings-dark','corners-dark','scope','scope-dark'){
 $im=[Drawing.Image]::FromFile("$pwd\checks\$name.bmp")
 $im.Save("$pwd\checks\$name.png",[Drawing.Imaging.ImageFormat]::Png);$im.Dispose()
}
if($env:DG_CHECK_ONLY -eq '1'){return}
Copy-Item checks/GestureDuo.exe release/GestureDuo.exe
Get-Item release/GestureDuo.exe | Select-Object Name,Length
