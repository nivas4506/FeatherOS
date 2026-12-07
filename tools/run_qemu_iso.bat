@echo off
setlocal EnableDelayedExpansion

pushd "%~dp0\.." >nul

set "QEMU="
if exist "C:\MinGW\ucrt64\bin\qemu-system-x86_64.exe" (
    set "QEMU=C:\MinGW\ucrt64\bin\qemu-system-x86_64.exe"
) else if exist "C:\Program Files\qemu\qemu-system-x86_64.exe" (
    set "QEMU=C:\Program Files\qemu\qemu-system-x86_64.exe"
) else (
    for /f "delims=" %%I in ('where qemu-system-x86_64.exe 2^>nul') do set "QEMU=%%I"
)

if not defined QEMU (
    echo [ERROR] qemu-system-x86_64.exe not found in MinGW, Program Files, or PATH.
    popd >nul
    exit /b 1
)

set "ISO_FILE="
for /f "delims=" %%F in ('dir /b /o-d "out\featheros-*.iso" "out\featheros-*.iso" 2^>nul') do (
    if not defined ISO_FILE set "ISO_FILE=out\%%F"
)

if not defined ISO_FILE (
    echo [ERROR] No ISO found in out\. Run .\build-iso.ps1 first.
    popd >nul
    exit /b 1
)

if not defined FEATHER_RAM set "FEATHER_RAM=4096M"
if not defined FEATHER_CPUS set "FEATHER_CPUS=4"

set "DISK_ARGS="
if exist "out\featheros-disk.qcow2" (
    set "DISK_ARGS=-drive file=out\featheros-disk.qcow2,if=virtio"
)

echo ==========================================================
echo   Launching FeatherOS ISO in QEMU: %ISO_FILE%
echo   RAM: %FEATHER_RAM% ^| vCPUs: %FEATHER_CPUS%
echo ==========================================================

"%QEMU%" ^
    -name "FeatherOS" ^
    -accel whpx,kernel-irqchip=off -accel tcg ^
    -m %FEATHER_RAM% ^
    -smp %FEATHER_CPUS% ^
    -vga virtio ^
    -display sdl ^
    -device intel-hda -device hda-duplex ^
    -netdev user,id=net0 ^
    -device virtio-net-pci,netdev=net0 ^
    -cdrom "%ISO_FILE%" ^
    -boot d ^
    %DISK_ARGS%

popd >nul
endlocal
