@echo off
setlocal

set QEMU="C:\MinGW\ucrt64\bin\qemu-system-x86_64.exe"
set KERNEL="build\featherkernel.elf"

echo ==========================================================
echo     Launching FeatherKernel (Bare-Metal OSDev Microkernel)
echo ==========================================================

if not exist %KERNEL% (
    echo [ERROR] %KERNEL% not found! Run scripts\build_featherkernel.sh first.
    exit /b 1
)

echo Booting FeatherKernel directly via Multiboot1 in QEMU...
echo (Type 'help' in the QEMU VGA window or serial console!)
echo ----------------------------------------------------------

%QEMU% ^
    -kernel %KERNEL% ^
    -m 128M ^
    -display sdl ^
    -serial mon:stdio

endlocal
