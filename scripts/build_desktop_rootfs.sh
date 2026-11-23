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

# 3. Chroot and install Weston Wayland desktop packages + apps + browser + audio + login + installer tools
echo " [*] Installing Weston, Wayland, browser, audio, greetd login, desktop apps & installer..."
chroot "${DESKTOP_STAGE}" /bin/sh -c "
apk update
apk add --no-cache weston weston-backend-drm weston-terminal weston-shell-desktop seatd mesa-dri-gallium udev dbus font-dejavu adwaita-icon-theme thunar mousepad badwolf alsa-utils greetd greetd-tuigreet curl htop iproute2 ca-certificates e2fsprogs sfdisk lsblk grub grub-bios shadow
"

# 3a. Configure default users (root & feather, password: feather) and groups
chroot "${DESKTOP_STAGE}" /bin/sh -c "
addgroup -S seat 2>/dev/null || true
id -u feather >/dev/null 2>&1 || adduser -D -s /bin/sh feather
adduser feather root 2>/dev/null || true
adduser feather video 2>/dev/null || true
adduser feather audio 2>/dev/null || true
adduser feather input 2>/dev/null || true
adduser feather seat 2>/dev/null || true
echo 'root:feather' | chpasswd
echo 'feather:feather' | chpasswd
"

# 3b. Compile FeatherOS AI Core (featherd, feather-ai, feather-capture) & llama.cpp (SLM + VLM)
echo " [*] Compiling FeatherOS AI Core (featherd, feather-ai, feather-capture)..."
mkdir -p "${DESKTOP_STAGE}/tmp/feather-src" "${DESKTOP_STAGE}/usr/share/feather/models"
cp "${ROOT_DIR}/src/ai-daemon/featherd.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/tools/feather-ai.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/tools/feather-capture.c" "${DESKTOP_STAGE}/tmp/feather-src/"

LLAMA_CACHE="${BUILD_DIR}/llama-cli"
MTMD_CACHE="${BUILD_DIR}/llama-mtmd-cli"
if [ -x "${LLAMA_CACHE}" ]; then
    echo " [*] Using cached musl llama-cli from ${LLAMA_CACHE}"
    cp "${LLAMA_CACHE}" "${DESKTOP_STAGE}/usr/bin/llama-cli"
    chmod +x "${DESKTOP_STAGE}/usr/bin/llama-cli"
fi
if [ -x "${MTMD_CACHE}" ]; then
    echo " [*] Using cached musl llama-mtmd-cli from ${MTMD_CACHE}"
    cp "${MTMD_CACHE}" "${DESKTOP_STAGE}/usr/bin/llama-mtmd-cli"
    chmod +x "${DESKTOP_STAGE}/usr/bin/llama-mtmd-cli"
fi

if [ ! -x "${DESKTOP_STAGE}/usr/bin/llama-cli" ] || [ ! -x "${DESKTOP_STAGE}/usr/bin/llama-mtmd-cli" ]; then
    echo " [*] Fetching llama.cpp source on host..."
    if [ ! -d "/tmp/llama.cpp" ]; then
        git clone --depth 1 https://github.com/ggml-org/llama.cpp.git /tmp/llama.cpp
    fi
    rm -rf "${DESKTOP_STAGE}/tmp/llama.cpp"
    cp -a /tmp/llama.cpp "${DESKTOP_STAGE}/tmp/llama.cpp"
fi

chroot "${DESKTOP_STAGE}" /bin/sh -c "
set -e
apk add --no-cache --virtual .feather-build gcc g++ musl-dev linux-headers
gcc -O2 -Wall -s /tmp/feather-src/featherd.c -o /usr/bin/featherd
gcc -O2 -Wall -s /tmp/feather-src/feather-ai.c -o /usr/bin/feather-ai
gcc -O2 -Wall -s /tmp/feather-src/feather-capture.c -o /usr/bin/feather-capture
chmod +x /usr/bin/featherd /usr/bin/feather-ai /usr/bin/feather-capture

if [ ! -x /usr/bin/llama-cli ] || [ ! -x /usr/bin/llama-mtmd-cli ]; then
    echo ' [*] Building llama-cli + llama-mtmd-cli (llama.cpp CPU/musl) for SLM & VLM...'
    apk add --no-cache --virtual .llama-build cmake make
    cmake -S /tmp/llama.cpp -B /tmp/llama.cpp/build \
        -DCMAKE_BUILD_TYPE=Release \
        -DBUILD_SHARED_LIBS=OFF \
        -DGGML_NATIVE=OFF \
        -DGGML_OPENMP=OFF \
        -DLLAMA_CURL=OFF \
        -DLLAMA_BUILD_TESTS=OFF \
        -DLLAMA_BUILD_TOOLS=ON
    if [ ! -x /usr/bin/llama-cli ]; then
        cmake --build /tmp/llama.cpp/build --target llama-cli -j\$(nproc)
        cp /tmp/llama.cpp/build/bin/llama-cli /usr/bin/llama-cli
        strip /usr/bin/llama-cli 2>/dev/null || true
        chmod +x /usr/bin/llama-cli
    fi
    if [ ! -x /usr/bin/llama-mtmd-cli ]; then
        cmake --build /tmp/llama.cpp/build --target llama-mtmd-cli -j\$(nproc)
        cp /tmp/llama.cpp/build/bin/llama-mtmd-cli /usr/bin/llama-mtmd-cli
        strip /usr/bin/llama-mtmd-cli 2>/dev/null || true
        chmod +x /usr/bin/llama-mtmd-cli
    fi
    rm -rf /tmp/llama.cpp
    apk del .llama-build
fi

apk del .feather-build
rm -rf /tmp/feather-src
"

# Cache compiled llama binaries so future rebuilds are instant
if [ -x "${DESKTOP_STAGE}/usr/bin/llama-cli" ] && [ ! -f "${LLAMA_CACHE}" ]; then
    cp "${DESKTOP_STAGE}/usr/bin/llama-cli" "${LLAMA_CACHE}"
fi
if [ -x "${DESKTOP_STAGE}/usr/bin/llama-mtmd-cli" ] && [ ! -f "${MTMD_CACHE}" ]; then
    cp "${DESKTOP_STAGE}/usr/bin/llama-mtmd-cli" "${MTMD_CACHE}"
fi

# Generate sleek 1280x720 FeatherOS dark midnight-gradient wallpaper
echo " [*] Generating FeatherOS desktop wallpaper..."
python3 - "${DESKTOP_STAGE}/usr/share/feather/wallpaper.png" << 'PYEOF'
import struct, sys, zlib
out_path = sys.argv[1]
w, h = 1280, 720
rows = []
for y in range(h):
    t = y / float(h - 1)
    r = int(11 + 14 * t)
    g = int(14 + 22 * t)
    b = int(26 + 38 * t)
    row = bytearray([0])
    # Subtle horizontal accent glow band near center
    glow = max(0.0, 1.0 - abs(t - 0.45) * 6.0)
    gr = min(255, int(r + 18 * glow))
    gg = min(255, int(g + 42 * glow))
    gb = min(255, int(b + 65 * glow))
    row.extend(bytes([gr, gg, gb]) * w)
    rows.append(bytes(row))

def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff)

raw = b"".join(rows)
png = (
    b"\x89PNG\r\n\x1a\n"
    + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    + chunk(b"IDAT", zlib.compress(raw, 6))
    + chunk(b"IEND", b"")
)
with open(out_path, "wb") as f:
    f.write(png)
PYEOF

# Install FeatherOS TUI Dashboard, OS Installer & branding
cp "${ROOT_DIR}/src/desktop/feather-tui" "${DESKTOP_STAGE}/usr/bin/feather-tui"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-tui"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-tui"

cp "${ROOT_DIR}/src/tools/feather-install" "${DESKTOP_STAGE}/usr/bin/feather-install"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-install"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-install"

if [ -f "${ROOT_DIR}/src/userspace/etc/featheros-release" ]; then
    cp "${ROOT_DIR}/src/userspace/etc/featheros-release" "${DESKTOP_STAGE}/etc/featheros-release"
fi
if [ -f "${ROOT_DIR}/src/userspace/etc/motd" ]; then
    cp "${ROOT_DIR}/src/userspace/etc/motd" "${DESKTOP_STAGE}/etc/motd"
fi

# 3c. Create FeatherOS Browser Start Page, Session Wrapper, and greetd Login Config
cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/feather/start.html"
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <title>FeatherOS v0.4 Start Portal</title>
  <style>
    body { background: #0f1322; color: #e2e8f0; font-family: sans-serif; margin: 40px auto; max-width: 720px; line-height: 1.6; }
    h1 { color: #38bdf8; margin-bottom: 4px; }
    .card { background: #1a2035; border: 1px solid #2d3756; border-radius: 8px; padding: 16px 20px; margin: 16px 0; }
    code { background: #0b0e1a; padding: 2px 6px; border-radius: 4px; color: #7dd3fc; }
    a { color: #38bdf8; text-decoration: none; margin-right: 16px; }
  </style>
</head>
<body>
  <h1>FeatherOS v0.4</h1>
  <p>AI-Native, Hyper-Efficient Wayland Linux Distribution (Linux 7.3.4 + Alpine Musl)</p>
  <div class="card">
    <h3>Quick Web Links</h3>
    <a href="https://lite.duckduckgo.com/lite/">DuckDuckGo Lite</a>
    <a href="https://en.wikipedia.org">Wikipedia</a>
    <a href="https://news.ycombinator.com">Hacker News</a>
    <a href="https://github.com/nivas4506/FeatherOS">FeatherOS GitHub</a>
  </div>
  <div class="card">
    <h3>Local Neural AI Commands (Terminal)</h3>
    <p><code>feather-ai status</code> &mdash; Daemon &amp; model telemetry</p>
    <p><code>feather-ai ask "Explain Linux zRAM"</code> &mdash; Local SmolLM2-135M inference</p>
    <p><code>feather-ai inspect "Describe this screen"</code> &mdash; Local SmolVLM-256M vision</p>
    <p><code>speaker-test -c 2 -t sine -l 1</code> &mdash; Test Intel HDA audio</p>
  </div>
</body>
</html>
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/bin/feather-session"
#!/bin/sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export GDK_BACKEND=wayland
export XDG_RUNTIME_DIR="/run/user/$(id -u)"
mkdir -p "${XDG_RUNTIME_DIR}"
chmod 0700 "${XDG_RUNTIME_DIR}"
exec dbus-run-session -- /usr/bin/weston --backend=drm-backend.so --use-pixman --log=/var/log/weston.log
EOF
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-session"

mkdir -p "${DESKTOP_STAGE}/etc/greetd"
cat << 'EOF' > "${DESKTOP_STAGE}/etc/greetd/config.toml"
[terminal]
vt = 1

[default_session]
command = "tuigreet --time --remember --greeting 'FeatherOS v0.4  |  Login: root or feather  |  Password: feather' --cmd /usr/bin/feather-session"
user = "root"
EOF

# 4. Configure Weston desktop shell & FeatherOS theme
mkdir -p "${DESKTOP_STAGE}/etc/xdg/weston"
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/weston/weston.ini"
[core]
backend=drm-backend.so
shell=desktop-shell.so
idle-time=0

[shell]
panel-position=top
panel-color=0xdd121624
clock-format=24h
background-image=/usr/share/feather/wallpaper.png
background-type=scale-crop
background-color=0xff0b0e1a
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

[launcher]
icon=/usr/share/weston/icon_window.png
path=/usr/bin/thunar

[launcher]
icon=/usr/share/weston/icon_editor.png
path=/usr/bin/mousepad

[launcher]
icon=/usr/share/weston/icon_ivi_clickdot.png
path=/usr/bin/badwolf file:///usr/share/feather/start.html
EOF

# 5. Create Desktop /init
cat << 'EOF' > "${DESKTOP_STAGE}/init"
#!/bin/sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root
export XDG_RUNTIME_DIR=/run/user/0
export GDK_BACKEND=wayland

mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev
mkdir -p /dev/pts /dev/shm /run /tmp /var/log /mnt/feather
mount -t devpts devpts /dev/pts
mount -t tmpfs tmpfs /dev/shm
mount -t tmpfs tmpfs /run
mount -t tmpfs tmpfs /tmp
mkdir -p /run/user/0 /run/feather
chmod 0700 /run/user/0
chmod 1777 /var/log /run/user

# Configure zRAM compressed swap (512 MB LZ4) if available
if [ -e /sys/block/zram0/disksize ]; then
    echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
    echo 536870912 > /sys/block/zram0/disksize 2>/dev/null || true
    mkswap /dev/zram0 >/dev/null 2>&1 && swapon /dev/zram0 2>/dev/null || true
fi

# Mount persistent VirtIO data / installed disk (/dev/vda1 or /dev/vda) if attached
for dev in /dev/vda1 /dev/vda; do
    if [ -b "$dev" ] && mount -t ext4 "$dev" /mnt/feather 2>/dev/null; then
        mkdir -p /mnt/feather/models /mnt/feather/home
        rm -rf /usr/share/feather/models
        ln -sf /mnt/feather/models /usr/share/feather/models
        ln -sf /mnt/feather/home /root/persistent
        echo " [*] Mounted persistent VirtIO disk ($dev -> /mnt/feather)"
        break
    fi
done

# Bring up VirtIO networking (loopback + DHCP on eth0)
ip link set lo up 2>/dev/null || true
if ip link show eth0 >/dev/null 2>&1; then
    ip link set eth0 up 2>/dev/null || true
    udhcpc -i eth0 -b -q >/var/log/udhcpc.log 2>&1 &
fi
[ -s /etc/resolv.conf ] || echo "nameserver 1.1.1.1" > /etc/resolv.conf

# Start udev, seatd, D-Bus machine-id, ALSA audio mixer, and FeatherOS AI Daemon
/sbin/udevd --daemon 2>/dev/null || true
udevadm trigger 2>/dev/null || true
dbus-uuidgen --ensure 2>/dev/null || true
if command -v amixer >/dev/null 2>&1; then
    amixer sset Master 85% unmute >/dev/null 2>&1 || true
    amixer sset PCM 85% unmute >/dev/null 2>&1 || true
fi
if [ -x /usr/bin/seatd ]; then
    /usr/bin/seatd -g root -u root >/var/log/seatd.log 2>&1 &
    sleep 1
fi
if [ -x /usr/bin/featherd ]; then
    /usr/bin/featherd >/var/log/featherd.log 2>&1 &
fi

hostname featheros

echo "=========================================================="
echo "  FeatherOS v0.4: Login + Wayland Desktop + Audio + AI"
echo "=========================================================="

if [ -x /usr/sbin/greetd ] && [ -f /etc/greetd/config.toml ]; then
    /usr/sbin/greetd --config /etc/greetd/config.toml
fi

# Fallback to direct Weston session if greetd exits or is unavailable
/usr/bin/feather-session
echo "Desktop session exited with status $?. Log:"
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
