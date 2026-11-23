#!/usr/bin/env bash
# Build FeatherOS Bare-Metal Microkernel (OSDev Meaty Skeleton)
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
KDIR="${ROOT_DIR}/src/feather-kernel"

echo "=========================================================="
echo "     Building FeatherKernel (Bare-Metal OSDev ELF32)      "
echo "=========================================================="

# Ensure 32-bit freestanding headers/toolchain support is present
if ! gcc -m32 -ffreestanding -x c -c - -o /dev/null <<< "int x;" 2>/dev/null; then
    echo " [*] Installing gcc-multilib for freestanding i386 ELF compilation..."
    apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y gcc-multilib
fi

cd "${KDIR}"
make clean
make all

SIZE_KB=$(du -k "${ROOT_DIR}/build/featherkernel.elf" | cut -f1)
echo "=========================================================="
echo " [✓] FeatherKernel built: build/featherkernel.elf (${SIZE_KB} KB)"
echo "=========================================================="
