@echo off
setlocal

set QEMU="C:\MinGW\ucrt64\bin\qemu-system-x86_64.exe"
set HDD="build\featheros-hdd.img"

echo ==========================================================
echo       Booting Installed FeatherOS from Virtual HDD        
echo ==========================================================

if not exist %HDD% (
    echo [ERROR] %HDD% not found!
    echo         First boot scripts\run_iso.bat and run 'feather-install /dev/vdb'
    echo         to install FeatherOS onto the virtual hard drive.
    exit /b 1
)

echo Starting installed FeatherOS from %HDD%...
echo (Press Ctrl+Alt+G to release mouse cursor, or close the window to exit)
echo ----------------------------------------------------------

%QEMU% ^
    -cpu max ^
    -drive file=%HDD%,format=raw,if=virtio ^
    -boot c ^
    -m 2048M ^
    -smp 2 ^
    -vga virtio ^
    -display sdl ^
    -audiodev sdl,id=snd0 ^
    -device intel-hda ^
    -device hda-duplex,audiodev=snd0 ^
    -netdev user,id=net0 ^
    -device virtio-net-pci,netdev=net0 ^
    -serial mon:stdio

endlocal
