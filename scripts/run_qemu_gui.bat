@echo off
setlocal EnableDelayedExpansion

:: Always run relative to the FeatherOS repository root (works even if double-clicked)
pushd "%~dp0\.." >nul

:: Locate QEMU binary (MinGW UCRT64, Program Files, or PATH)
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

:: Configurable VM resources (override via environment variables if desired)
if not defined FEATHER_RAM set "FEATHER_RAM=3072M"
if not defined FEATHER_CPUS set "FEATHER_CPUS=2"

set "KERNEL=build\bzImage"
set "BOOT_INITRD=build\boot_initramfs.cpio.gz"
set "SQUASHFS=build\featheros-root.squashfs"
set "INITRAMFS=build\desktop_initramfs.cpio.gz"
set "EXTRA_ARGS="

if exist "%BOOT_INITRD%" if exist "%SQUASHFS%" (
    set "INITRAMFS=%BOOT_INITRD%"
    set "EXTRA_ARGS=-drive file=%SQUASHFS%,format=raw,if=virtio,readonly=on"
    echo  [*] Fast Boot Mode                 : SquashFS + Persistent OverlayFS
) else if not exist "%INITRAMFS%" (
    set "INITRAMFS=build\initramfs.cpio.gz"
)

echo ==========================================================
echo        Launching FeatherOS v0.5 Graphical Desktop         
echo ==========================================================

if not exist "%KERNEL%" (
    echo [ERROR] Kernel binary "%KERNEL%" not found!
    popd >nul
    exit /b 1
)

if not exist "%INITRAMFS%" (
    echo [ERROR] Rootfs "%INITRAMFS%" not found!
    popd >nul
    exit /b 1
)

set "DATA_DISK=build\featheros-data.img"
set "HDD_DISK=build\featheros-hdd.img"

if exist "%DATA_DISK%" (
    echo  [*] Persistent Data + SLM/VLM Disk : %DATA_DISK%
    set "EXTRA_ARGS=!EXTRA_ARGS! -drive file=%DATA_DISK%,format=raw,if=virtio"
)
if exist "%HDD_DISK%" (
    echo  [*] Secondary Target HDD           : %HDD_DISK%
    set "EXTRA_ARGS=!EXTRA_ARGS! -drive file=%HDD_DISK%,format=raw,if=virtio"
)

echo  [*] Resources : %FEATHER_RAM% RAM ^| %FEATHER_CPUS% vCPUs ^| VirtIO-GPU + VirtIO-Net
echo  [*] Controls  : Close window to exit (Ctrl+Alt+G releases cursor if grabbed)
echo ----------------------------------------------------------

"%QEMU%" ^
    -name "FeatherOS v0.5" ^
    -accel whpx,kernel-irqchip=off -accel tcg ^
    -kernel "%KERNEL%" ^
    -initrd "%INITRAMFS%" ^
    -m %FEATHER_RAM% ^
    -smp %FEATHER_CPUS% ^
    -vga virtio ^
    -display sdl ^
    -device intel-hda -device hda-duplex ^
    -netdev user,id=net0 ^
    -device virtio-net-pci,netdev=net0 ^
    %EXTRA_ARGS% ^
    -serial mon:stdio ^
    -append "console=tty0 console=ttyS0 rdinit=/init quiet loglevel=3 noapic"

popd >nul
endlocal
