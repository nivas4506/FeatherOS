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

%QEMU% ^
    -cdrom %ISO% ^
    -boot d ^
    -m 2048M ^
    -smp 2 ^
    -vga virtio ^
    -display sdl ^
    -serial mon:stdio

endlocal
