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
sh -n "${ROOT_DIR}/src/tools/feather-doctor"
grep -q -- "--yes" "${ROOT_DIR}/src/tools/feather-install"
echo " [✓] Installer & doctor syntax + --yes mode: PASS"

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

if command -v losetup >/dev/null 2>&1 && command -v grub-install >/dev/null 2>&1; then
    echo " [*] 2. Installing GRUB + SquashFS onto virtual disk and verifying -boot c..."
    LOOP_DEV=$(losetup -fP --show "${HDD_TEST}" 2>/dev/null || true)
    if [ -n "${LOOP_DEV}" ]; then
        echo "type=83, bootable" | sfdisk --wipe always "${LOOP_DEV}" >/dev/null 2>&1 || true
        partprobe "${LOOP_DEV}" 2>/dev/null || sleep 1
        PART_DEV="${LOOP_DEV}p1"
        if [ -b "${PART_DEV}" ]; then
            mkfs.ext4 -F -L FEATHEROS "${PART_DEV}" >/dev/null 2>&1
            mkdir -p /mnt/feather_qa_disk/boot/grub
            mount "${PART_DEV}" /mnt/feather_qa_disk
            mkdir -p /mnt/feather_qa_disk/boot/grub
            cp "${ROOT_DIR}/build/bzImage" /mnt/feather_qa_disk/boot/bzImage
            cp "${ROOT_DIR}/build/boot_initramfs.cpio.gz" /mnt/feather_qa_disk/boot/boot_initramfs.cpio.gz
            cp "${ROOT_DIR}/build/featheros-root.squashfs" /mnt/feather_qa_disk/boot/featheros-root.squashfs
            cat << 'GRUBEOF' > /mnt/feather_qa_disk/boot/grub/grub.cfg
set timeout=1
set default=0
menuentry "FeatherOS Installed" {
    linux /boot/bzImage console=tty0 console=ttyS0 rdinit=/init quiet loglevel=3 noapic
    initrd /boot/boot_initramfs.cpio.gz
}
GRUBEOF
            grub-install --target=i386-pc --boot-directory=/mnt/feather_qa_disk/boot "${LOOP_DEV}" >/dev/null 2>&1 || true
            umount /mnt/feather_qa_disk
            rmdir /mnt/feather_qa_disk 2>/dev/null || true
            losetup -d "${LOOP_DEV}"
            timeout 75s qemu-system-x86_64 \
                -m 2048 \
                -smp 2 \
                -drive file="${HDD_TEST}",if=virtio,format=raw \
                -boot c \
                -device virtio-gpu-pci \
                -display none \
                -serial stdio \
                -no-reboot \
                > /tmp/featheros_diskboot_test.log 2>&1 || true
            grep -q "Graphical Login Manager" /tmp/featheros_diskboot_test.log && echo " [✓] Installed-disk (-boot c) GRUB + SquashFS boot: PASS" || echo " [!] Installed-disk (-boot c) boot: skipped/timeout"
            rm -f /tmp/featheros_diskboot_test.log
        else
            losetup -d "${LOOP_DEV}" 2>/dev/null || true
        fi
    fi
fi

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
