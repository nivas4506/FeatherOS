#!/usr/bin/env bash
# FeatherOS Automated Headless QEMU Boot Smoke Test
# Verifies that build/featheros.iso boots via SquashFS + OverlayFS to feather-login.
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
ISO_PATH="${ROOT_DIR}/build/featheros.iso"
LOG_FILE="/tmp/featheros_smoke_test.log"

if [ ! -f "${ISO_PATH}" ]; then
    echo " [✗] Error: ${ISO_PATH} not found. Run build_desktop_rootfs.sh and build_iso.sh first."
    exit 1
fi

if ! command -v qemu-system-x86_64 >/dev/null 2>&1; then
    echo " [✗] Error: qemu-system-x86_64 not found in PATH."
    exit 1
fi

echo "=========================================================="
echo "       FeatherOS v1.0 Automated QEMU Boot Smoke Test      "
echo "=========================================================="
echo " [*] Booting ${ISO_PATH} headlessly (timeout 100s)..."

rm -f "${LOG_FILE}"
BOOT_ISO="${ISO_PATH}"
if [[ "${ISO_PATH}" == /mnt/* ]]; then
    BOOT_ISO="/tmp/featheros_smoke.iso"
    cp -f "${ISO_PATH}" "${BOOT_ISO}"
fi
timeout 100s qemu-system-x86_64 \
    -m 2048 \
    -smp 2 \
    -cdrom "${BOOT_ISO}" \
    -boot d \
    -device virtio-gpu-pci \
    -display none \
    -serial stdio \
    -no-reboot \
    > "${LOG_FILE}" 2>&1 || true
if [ "${BOOT_ISO}" = "/tmp/featheros_smoke.iso" ]; then
    rm -f "${BOOT_ISO}"
fi

echo " [*] Checking serial boot markers..."
grep -q "FeatherOS fast boot: locating SquashFS rootfs" "${LOG_FILE}" || {
    echo " [✗] Missing SquashFS fast boot marker!"
    tail -n 30 "${LOG_FILE}"
    exit 1
}
grep -qE "Mounted SquashFS root (directly|from)" "${LOG_FILE}" || {
    echo " [✗] Missing SquashFS mount marker!"
    tail -n 30 "${LOG_FILE}"
    exit 1
}
grep -q "Graphical Login Manager" "${LOG_FILE}" || {
    echo " [✗] Missing Graphical Login Manager marker!"
    tail -n 30 "${LOG_FILE}"
    exit 1
}

echo " [✓] SquashFS fast boot: PASS"
echo " [✓] Rootfs mount:        PASS"
echo " [✓] Display manager:     PASS"
echo "=========================================================="
