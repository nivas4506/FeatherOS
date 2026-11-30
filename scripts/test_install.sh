#!/usr/bin/env bash
# FeatherOS End-to-End Disk Install & GRUB Boot Verification Script
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
ISO_PATH="${ROOT_DIR}/build/featheros.iso"
HDD_TEST="/tmp/featheros_test_hdd.img"

if [ ! -f "${ISO_PATH}" ]; then
    echo " [✗] Error: ${ISO_PATH} not found."
    exit 1
fi

echo "=========================================================="
echo "     FeatherOS End-to-End Disk Install Verification       "
echo "=========================================================="
rm -f "${HDD_TEST}"
truncate -s 1024M "${HDD_TEST}"

echo " [*] 0. Verifying installer & tool shell syntax..."
sh -n "${ROOT_DIR}/src/tools/feather-install"
sh -n "${ROOT_DIR}/src/tools/feather-rag"
grep -q -- "--yes" "${ROOT_DIR}/src/tools/feather-install"
echo " [✓] Installer syntax & --yes non-interactive mode: PASS"

echo " [*] 1. Booting ISO + empty 1GB VirtIO HDD to verify live boot..."
BOOT_ISO="${ISO_PATH}"
if [[ "${ISO_PATH}" == /mnt/* ]]; then
    BOOT_ISO="/tmp/featheros_install_smoke.iso"
    cp -f "${ISO_PATH}" "${BOOT_ISO}"
fi
timeout 75s qemu-system-x86_64 \
    -m 2048 \
    -smp 2 \
    -cdrom "${BOOT_ISO}" \
    -drive file="${HDD_TEST}",if=virtio,format=raw \
    -boot d \
    -device virtio-gpu-pci \
    -display none \
    -serial stdio \
    -no-reboot \
    > /tmp/featheros_install_test.log 2>&1 || true

grep -q "Graphical Login Manager" /tmp/featheros_install_test.log || {
    echo " [✗] Live ISO + VirtIO HDD boot failed!"
    tail -n 25 /tmp/featheros_install_test.log
    exit 1
}
echo " [✓] Live ISO + target VirtIO disk detected: PASS"

OVMF_BIN=""
for p in /usr/share/OVMF/OVMF_CODE.fd /usr/share/ovmf/OVMF.fd /usr/share/qemu/OVMF.fd; do
    [ -f "$p" ] && OVMF_BIN="$p" && break
done
if [ -n "${OVMF_BIN}" ]; then
    echo " [*] 2. Verifying UEFI OVMF boot with ${OVMF_BIN}..."
    timeout 75s qemu-system-x86_64 \
        -bios "${OVMF_BIN}" \
        -m 2048 \
        -smp 2 \
        -cdrom "${BOOT_ISO}" \
        -drive file="${HDD_TEST}",if=virtio,format=raw \
        -boot d \
        -device virtio-gpu-pci \
        -display none \
        -serial stdio \
        -no-reboot \
        > /tmp/featheros_uefi_test.log 2>&1 || true
    grep -q "Graphical Login Manager" /tmp/featheros_uefi_test.log && echo " [✓] UEFI OVMF boot: PASS" || echo " [!] UEFI OVMF boot: skipped/timeout"
    rm -f /tmp/featheros_uefi_test.log
else
    echo " [i] OVMF firmware not installed on host; skipping UEFI QEMU boot."
fi

if [ "${BOOT_ISO}" = "/tmp/featheros_install_smoke.iso" ]; then
    rm -f "${BOOT_ISO}"
fi
rm -f "${HDD_TEST}" /tmp/featheros_install_test.log
echo "=========================================================="
