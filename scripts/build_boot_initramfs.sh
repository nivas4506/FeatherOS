#!/usr/bin/env bash
# FeatherOS Tiny SquashFS + OverlayFS Boot Initramfs Builder (~1 MB)
# Unpacks in <1s, mounts featheros-root.squashfs + persistent OverlayFS, and switch_root's into /init.
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
STAGE="/tmp/featheros_boot_initrd"
BUSYBOX_BIN="${BUILD_DIR}/busybox-static"
OUT="${BUILD_DIR}/boot_initramfs.cpio.gz"

echo "=========================================================="
echo "    Building FeatherOS Tiny SquashFS Boot Initramfs       "
echo "=========================================================="

if [ ! -x "${BUSYBOX_BIN}" ]; then
    echo " [*] Downloading static musl BusyBox..."
    curl -fsSL "https://busybox.net/downloads/binaries/1.35.0-x86_64-linux-musl/busybox" -o "${BUSYBOX_BIN}"
    chmod +x "${BUSYBOX_BIN}"
fi

rm -rf "${STAGE}"
mkdir -p "${STAGE}"/{bin,sbin,proc,sys,dev,mnt/lower,mnt/persist,mnt/iso,mnt/ram,newroot}

cp "${BUSYBOX_BIN}" "${STAGE}/bin/busybox"
chmod +x "${STAGE}/bin/busybox"

for cmd in sh mount umount mkdir sleep switch_root echo cat ls ln rm mv grep mdev mountpoint sync; do
    ln -sf busybox "${STAGE}/bin/${cmd}"
done
ln -sf /bin/busybox "${STAGE}/sbin/switch_root"

cat << 'EOF' > "${STAGE}/init"
#!/bin/sh
export PATH=/bin:/sbin

mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev

echo " [*] FeatherOS fast boot: locating SquashFS rootfs..."

# Wait briefly for VirtIO/SCSI/CD-ROM block devices
i=0
while [ $i -lt 30 ]; do
    [ -b /dev/vda ] || [ -b /dev/sr0 ] || [ -b /dev/sda ] && break
    sleep 0.1
    i=$((i + 1))
done

LOWER_MOUNTED=0

# 1. Check for direct SquashFS VirtIO block device (fastest QEMU mode)
for dev in /dev/vda /dev/vdb /dev/vdc /dev/sda /dev/sdb; do
    if [ -b "$dev" ] && mount -t squashfs -o ro "$dev" /mnt/lower 2>/dev/null; then
        echo " [*] Mounted SquashFS root directly from $dev"
        LOWER_MOUNTED=1
        break
    fi
done

# 2. Check for SquashFS file inside ISO (/dev/sr0) or installed ext4 partition (with atomic OTA swap)
if [ "$LOWER_MOUNTED" -eq 0 ]; then
    for dev in /dev/sr0 /dev/vda1 /dev/vdb1 /dev/sda1; do
        if [ -b "$dev" ] && mount -o ro "$dev" /mnt/iso 2>/dev/null; then
            if [ -f /mnt/iso/boot/featheros-root.squashfs.next ] && [ "$dev" != "/dev/sr0" ]; then
                if mount -o remount,rw /mnt/iso 2>/dev/null; then
                    echo " [*] Applying staged atomic SquashFS OTA update..."
                    [ -f /mnt/iso/boot/featheros-root.squashfs ] && mv /mnt/iso/boot/featheros-root.squashfs /mnt/iso/boot/featheros-root.squashfs.prev
                    mv /mnt/iso/boot/featheros-root.squashfs.next /mnt/iso/boot/featheros-root.squashfs
                    sync
                    mount -o remount,ro /mnt/iso 2>/dev/null || true
                fi
            fi
            if [ -f /mnt/iso/boot/featheros-root.squashfs ]; then
                if mount -t squashfs -o ro,loop /mnt/iso/boot/featheros-root.squashfs /mnt/lower 2>/dev/null; then
                    echo " [*] Mounted SquashFS root from $dev:/boot/featheros-root.squashfs"
                    LOWER_MOUNTED=1
                    break
                elif [ -f /mnt/iso/boot/featheros-root.squashfs.prev ] && mount -t squashfs -o ro,loop /mnt/iso/boot/featheros-root.squashfs.prev /mnt/lower 2>/dev/null; then
                    echo " [!] New SquashFS failed; rolled back to .prev!"
                    LOWER_MOUNTED=1
                    break
                fi
            fi
            umount /mnt/iso 2>/dev/null || true
        fi
    done
fi

if [ "$LOWER_MOUNTED" -eq 0 ]; then
    echo " [!] ERROR: Could not locate featheros-root.squashfs!"
    echo "     Dropping to emergency initramfs shell..."
    exec /bin/sh
fi

# 3. Locate persistent ext4 disk for OverlayFS writable layer (survives reboots!)
PERSIST_MOUNTED=0
for dev in /dev/vda1 /dev/vdb1 /dev/vdc1 /dev/vda /dev/vdb /dev/vdc /dev/sda1 /dev/sdb1; do
    if [ -b "$dev" ] && mount -t ext4 "$dev" /mnt/persist 2>/dev/null; then
        if touch /mnt/persist/.rw_test 2>/dev/null; then
            rm -f /mnt/persist/.rw_test
            mkdir -p /mnt/persist/overlay/upper /mnt/persist/overlay/work /mnt/persist/models /mnt/persist/home
            UPPER=/mnt/persist/overlay/upper
            WORK=/mnt/persist/overlay/work
            PERSIST_MOUNTED=1
            echo " [*] Persistent OverlayFS enabled on $dev (apps & files survive reboots)"
            break
        else
            umount /mnt/persist 2>/dev/null || true
            echo " [!] $dev mounted read-only; skipping persistent layer."
        fi
    fi
done

# Fallback to RAM tmpfs writable layer if no ext4 disk is attached
if [ "$PERSIST_MOUNTED" -eq 0 ]; then
    mount -t tmpfs tmpfs /mnt/ram
    mkdir -p /mnt/ram/upper /mnt/ram/work
    UPPER=/mnt/ram/upper
    WORK=/mnt/ram/work
    echo " [*] Live mode: OverlayFS using RAM writable layer"
fi

# 4. Mount unified OverlayFS root and switch_root into FeatherOS /init
mount -t overlay overlay -o "lowerdir=/mnt/lower,upperdir=${UPPER},workdir=${WORK}" /newroot

mkdir -p /newroot/mnt/feather /newroot/proc /newroot/sys /newroot/dev
if [ "$PERSIST_MOUNTED" -eq 1 ]; then
    mount --move /mnt/persist /newroot/mnt/feather 2>/dev/null || true
fi

umount /proc 2>/dev/null || true
umount /sys 2>/dev/null || true
umount /dev 2>/dev/null || true

exec switch_root /newroot /init
EOF
chmod +x "${STAGE}/init"

(cd "${STAGE}" && find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -9 > /tmp/boot_initramfs.cpio.gz)
cp -f /tmp/boot_initramfs.cpio.gz "${OUT}"
rm -rf "${STAGE}" /tmp/boot_initramfs.cpio.gz

SIZE_KB=$(du -k "${OUT}" | cut -f1)
echo " [✓] Tiny Boot Initramfs built: ${OUT} (${SIZE_KB} KB)"
