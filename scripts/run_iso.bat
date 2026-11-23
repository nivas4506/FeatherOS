@echo off
setlocal

set QEMU="C:\MinGW\ucrt64\bin\qemu-system-x86_64.exe"
set ISO="build\featheros.iso"

echo ==========================================================
echo        Booting FeatherOS Hybrid ISO in QEMU              
echo ==========================================================

if not exist %ISO% (
    echo [ERROR] ISO image %ISO% not found! Run scripts\build_iso.sh first.
    exit /b 1
)

echo Starting FeatherOS from %ISO%...
echo (Press Ctrl+Alt+G to release mouse cursor, or close the window to exit)
echo ----------------------------------------------------------

set DATA_DISK=build\featheros-data.img
set HDD_DISK=build\featheros-hdd.img
set EXTRA_ARGS=
if exist "%DATA_DISK%" (
    echo Attaching persistent VirtIO data and AI model disk: %DATA_DISK%
    set EXTRA_ARGS=%EXTRA_ARGS% -drive file=%DATA_DISK%,format=raw,if=virtio
)
if exist "%HDD_DISK%" (
    echo Attaching target installation HDD: %HDD_DISK%
    set EXTRA_ARGS=%EXTRA_ARGS% -drive file=%HDD_DISK%,format=raw,if=virtio
)

%QEMU% ^
    -cpu max ^
    -cdrom %ISO% ^
    -boot d ^
    -m 2048M ^
    -smp 2 ^
    -vga virtio ^
    -display sdl ^
    -audiodev sdl,id=snd0 ^
    -device intel-hda ^
    -device hda-duplex,audiodev=snd0 ^
    -netdev user,id=net0 ^
    -device virtio-net-pci,netdev=net0 ^
    %EXTRA_ARGS% ^
    -serial mon:stdio

endlocal
