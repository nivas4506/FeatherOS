@echo off
setlocal

set QEMU="C:\MinGW\ucrt64\bin\qemu-system-x86_64.exe"
set KERNEL="build\bzImage"
set INITRAMFS="build\desktop_initramfs.cpio.gz"

if not exist %INITRAMFS% (
    set INITRAMFS="build\initramfs.cpio.gz"
)

echo ==========================================================
echo          Launching FeatherOS in Graphical Window          
echo ==========================================================

if not exist %KERNEL% (
    echo [ERROR] Kernel binary %KERNEL% not found!
    exit /b 1
)

if not exist %INITRAMFS% (
    echo [ERROR] Rootfs %INITRAMFS% not found!
    exit /b 1
)

echo Starting FeatherOS in high-res graphical display window...
echo (Press Ctrl+Alt+G to release mouse cursor, or close the window to exit)
echo ----------------------------------------------------------

set DATA_DISK=build\featheros-data.img
set EXTRA_ARGS=
if exist "%DATA_DISK%" (
    echo Attaching persistent VirtIO data and AI model disk: %DATA_DISK%
    set EXTRA_ARGS=-drive file=%DATA_DISK%,format=raw,if=virtio
)

%QEMU% ^
    -cpu max ^
    -kernel %KERNEL% ^
    -initrd %INITRAMFS% ^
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
    -serial mon:stdio ^
    -append "console=tty0 console=ttyS0 rdinit=/init quiet loglevel=3 noapic"

endlocal
