#!/usr/bin/env bash
# FeatherOS Bootable Hybrid ISO Builder (Milestone 5)
# Produces build/featheros.iso with GRUB boot menu for Desktop & Minimal Console
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
ISO_STAGE="/tmp/featheros_iso_stage"
ISO_OUT="${BUILD_DIR}/featheros.iso"

KERNEL="${BUILD_DIR}/bzImage"
BOOT_INITRD="${BUILD_DIR}/boot_initramfs.cpio.gz"
SQUASHFS_IMG="${BUILD_DIR}/featheros-root.squashfs"
DESKTOP_INITRD="${BUILD_DIR}/desktop_initramfs.cpio.gz"
MINIMAL_INITRD="${BUILD_DIR}/initramfs.cpio.gz"

echo "=========================================================="
echo "        Building FeatherOS Bootable Hybrid ISO            "
echo "=========================================================="

if [ ! -f "${KERNEL}" ]; then
    echo " [✗] Error: ${KERNEL} not found!"
    exit 1
fi

# Ensure GRUB ISO tools are installed
if ! command -v grub-mkrescue >/dev/null 2>&1 || ! command -v xorriso >/dev/null 2>&1; then
    echo " [*] Installing grub-pc-bin, grub-efi-amd64-bin, xorriso, mtools..."
    apt-get update
    DEBIAN_FRONTEND=noninteractive apt-get install -y grub-pc-bin grub-efi-amd64-bin grub-common xorriso mtools
fi

rm -rf "${ISO_STAGE}"
mkdir -p "${ISO_STAGE}/boot/grub"

echo " [*] Copying kernel and SquashFS/initramfs images..."
cp "${KERNEL}" "${ISO_STAGE}/boot/bzImage"

if [ -f "${BOOT_INITRD}" ] && [ -f "${SQUASHFS_IMG}" ]; then
    cp "${BOOT_INITRD}" "${ISO_STAGE}/boot/boot_initramfs.cpio.gz"
    cp "${SQUASHFS_IMG}" "${ISO_STAGE}/boot/featheros-root.squashfs"
    GRUB_DESKTOP_INITRD="/boot/boot_initramfs.cpio.gz"
else
    cp "${DESKTOP_INITRD}" "${ISO_STAGE}/boot/desktop_initramfs.cpio.gz"
    GRUB_DESKTOP_INITRD="/boot/desktop_initramfs.cpio.gz"
fi
if [ -f "${MINIMAL_INITRD}" ]; then
    cp "${MINIMAL_INITRD}" "${ISO_STAGE}/boot/initramfs.cpio.gz"
fi

cat << EOF > "${ISO_STAGE}/boot/grub/grub.cfg"
set timeout=3
set default=0

menuentry "FeatherOS Desktop (Fast SquashFS + OverlayFS + AI)" {
    linux /boot/bzImage console=tty0 console=ttyS0 rdinit=/init quiet loglevel=3 noapic
    initrd ${GRUB_DESKTOP_INITRD}
}

menuentry "FeatherOS Minimal Console (Sub-Second Boot)" {
    linux /boot/bzImage console=tty0 console=ttyS0 rdinit=/init quiet loglevel=3 noapic
    initrd /boot/initramfs.cpio.gz
}

menuentry "FeatherOS Recovery Shell" {
    linux /boot/bzImage console=tty0 console=ttyS0 rdinit=/bin/sh noapic
    initrd ${GRUB_DESKTOP_INITRD}
}
EOF

echo " [*] Generating hybrid bootable ISO at ${ISO_OUT}..."
grub-mkrescue -o "${ISO_OUT}" "${ISO_STAGE}" 2>&1

SIZE_MB=$(du -m "${ISO_OUT}" | cut -f1)
echo "=========================================================="
echo " [✓] FeatherOS Bootable ISO successfully created!"
echo " [✓] Output: ${ISO_OUT} (${SIZE_MB} MB)"
echo "=========================================================="
