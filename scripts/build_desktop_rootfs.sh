#!/usr/bin/env bash
# FeatherOS Wayland Graphical Desktop Rootfs Assembler
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
DESKTOP_STAGE="/tmp/featheros_desktop_rootfs"
INITRAMFS_OUT="${BUILD_DIR}/desktop_initramfs.cpio.gz"

echo "=========================================================="
echo "      Building FeatherOS Wayland Desktop Rootfs           "
echo "=========================================================="

mkdir -p "${BUILD_DIR}"
rm -rf "${DESKTOP_STAGE}"
mkdir -p "${DESKTOP_STAGE}"

# 1. Download Alpine minirootfs base (lightweight Musl environment)
echo " [*] Downloading Alpine minirootfs base..."
cd /tmp
TARBALL="alpine-minirootfs-3.21.3-x86_64.tar.gz"
if [ ! -f "/tmp/${TARBALL}" ]; then
    curl -fsSL "https://dl-cdn.alpinelinux.org/alpine/v3.21/releases/x86_64/${TARBALL}" -o "/tmp/${TARBALL}" || \
    curl -fsSL "https://dl-cdn.alpinelinux.org/alpine/v3.20/releases/x86_64/alpine-minirootfs-3.20.3-x86_64.tar.gz" -o "/tmp/${TARBALL}"
fi

echo " [*] Extracting base system into ${DESKTOP_STAGE}..."
tar -xzf "/tmp/${TARBALL}" -C "${DESKTOP_STAGE}"

# 2. Setup DNS and Repositories for Chroot
mkdir -p "${DESKTOP_STAGE}/etc/apk"
echo "nameserver 1.1.1.1" > "${DESKTOP_STAGE}/etc/resolv.conf"
cat << 'EOF' > "${DESKTOP_STAGE}/etc/apk/repositories"
https://dl-cdn.alpinelinux.org/alpine/v3.21/main
https://dl-cdn.alpinelinux.org/alpine/v3.21/community
EOF

# 3. Chroot and install Weston Wayland desktop packages + build FeatherOS AI binaries
echo " [*] Installing Weston, Wayland, cursor theme, and GPU drivers..."
chroot "${DESKTOP_STAGE}" /bin/sh -c "
apk update
apk add --no-cache weston weston-backend-drm weston-terminal weston-shell-desktop seatd mesa-dri-gallium udev dbus font-dejavu adwaita-icon-theme shadow
"

# 3b. Compile FeatherOS AI Daemon (featherd), CLI (feather-ai), and Vision Capture (feather-capture)
echo " [*] Compiling FeatherOS AI Core (featherd, feather-ai, feather-capture)..."
mkdir -p "${DESKTOP_STAGE}/tmp/feather-src" "${DESKTOP_STAGE}/usr/share/feather/models"
cp "${ROOT_DIR}/src/ai-daemon/featherd.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/tools/feather-ai.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/tools/feather-capture.c" "${DESKTOP_STAGE}/tmp/feather-src/"

chroot "${DESKTOP_STAGE}" /bin/sh -c "
apk add --no-cache --virtual .feather-build gcc musl-dev linux-headers
gcc -O2 -Wall -s /tmp/feather-src/featherd.c -o /usr/bin/featherd
gcc -O2 -Wall -s /tmp/feather-src/feather-ai.c -o /usr/bin/feather-ai
gcc -O2 -Wall -s /tmp/feather-src/feather-capture.c -o /usr/bin/feather-capture
chmod +x /usr/bin/featherd /usr/bin/feather-ai /usr/bin/feather-capture
apk del .feather-build
rm -rf /tmp/feather-src
"

# Install FeatherOS TUI Dashboard & branding
cp "${ROOT_DIR}/src/desktop/feather-tui" "${DESKTOP_STAGE}/usr/bin/feather-tui"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-tui"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-tui"

if [ -f "${ROOT_DIR}/src/userspace/etc/featheros-release" ]; then
    cp "${ROOT_DIR}/src/userspace/etc/featheros-release" "${DESKTOP_STAGE}/etc/featheros-release"
fi
if [ -f "${ROOT_DIR}/src/userspace/etc/motd" ]; then
    cp "${ROOT_DIR}/src/userspace/etc/motd" "${DESKTOP_STAGE}/etc/motd"
fi

# 4. Configure Weston desktop shell & FeatherOS theme
mkdir -p "${DESKTOP_STAGE}/etc/xdg/weston"
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/weston/weston.ini"
[core]
backend=drm-backend.so
shell=desktop-shell.so
idle-time=0

[shell]
panel-position=top
panel-color=0xdd1a1a24
clock-format=24h
background-color=0xff0f0f17
locking=false
animation=zoom
cursor-theme=Adwaita
cursor-size=24

[launcher]
icon=/usr/share/weston/icon_terminal.png
path=/usr/bin/weston-terminal

[launcher]
icon=/usr/share/weston/icon_flower.png
path=/usr/bin/weston-terminal --shell=/usr/bin/feather-tui
EOF

# 5. Create Desktop /init
cat << 'EOF' > "${DESKTOP_STAGE}/init"
#!/bin/sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root
export XDG_RUNTIME_DIR=/run/user/0

mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev
mkdir -p /dev/pts /dev/shm /run /tmp /var/log
mount -t devpts devpts /dev/pts
mount -t tmpfs tmpfs /dev/shm
mount -t tmpfs tmpfs /run
mount -t tmpfs tmpfs /tmp
mkdir -p /run/user/0 /run/feather
chmod 0700 /run/user/0

# Configure zRAM compressed swap (512 MB LZ4) if available
if [ -e /sys/block/zram0/disksize ]; then
    echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
    echo 536870912 > /sys/block/zram0/disksize 2>/dev/null || true
    mkswap /dev/zram0 >/dev/null 2>&1 && swapon /dev/zram0 2>/dev/null || true
fi

# Start udev, seatd, and FeatherOS AI Daemon (featherd)
/sbin/udevd --daemon 2>/dev/null || true
udevadm trigger 2>/dev/null || true
if [ -x /usr/bin/seatd ]; then
    /usr/bin/seatd -g root -u root >/var/log/seatd.log 2>&1 &
    sleep 1
fi
if [ -x /usr/bin/featherd ]; then
    /usr/bin/featherd >/var/log/featherd.log 2>&1 &
fi

hostname featheros

echo "=========================================================="
echo "   Starting FeatherOS Wayland Desktop + AI Core (featherd)"
echo "=========================================================="

/usr/bin/weston --backend=drm-backend.so --use-pixman --log=/var/log/weston.log
echo "Weston exited with status $?. Log:"
cat /var/log/weston.log 2>/dev/null || true
echo "Dropping to rescue shell..."
exec /bin/sh
EOF
chmod +x "${DESKTOP_STAGE}/init"

# 6. Compress rootfs into initramfs
echo " [*] Compressing desktop rootfs into ${INITRAMFS_OUT}..."
cd "${DESKTOP_STAGE}"
find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -1 > "${INITRAMFS_OUT}"
cd "${ROOT_DIR}"

SIZE_MB=$(du -m "${INITRAMFS_OUT}" | cut -f1)
echo "=========================================================="
echo " [✓] FeatherOS Desktop Rootfs successfully built!"
echo " [✓] Output: ${INITRAMFS_OUT} (${SIZE_MB} MB)"
echo "=========================================================="
