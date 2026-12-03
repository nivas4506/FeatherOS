#!/usr/bin/env bash
# FeatherOS Wayland Graphical Desktop Rootfs Assemble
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

# 1. Download Alpine minirootfs base (lightweight Musl environment, x86_64 or aarch64)
ARCH="${ARCH:-x86_64}"
echo " [*] Downloading Alpine minirootfs base (${ARCH})..."
cd /tmp
TARBALL="alpine-minirootfs-3.21.3-${ARCH}.tar.gz"
if [ ! -f "/tmp/${TARBALL}" ]; then
    curl -fsSL "https://dl-cdn.alpinelinux.org/alpine/v3.21/releases/${ARCH}/${TARBALL}" -o "/tmp/${TARBALL}" || \
    curl -fsSL "https://dl-cdn.alpinelinux.org/alpine/v3.20/releases/${ARCH}/alpine-minirootfs-3.20.3-${ARCH}.tar.gz" -o "/tmp/${TARBALL}"
fi

echo " [*] Extracting base system into ${DESKTOP_STAGE}..."
tar -xzf "/tmp/${TARBALL}" -C "${DESKTOP_STAGE}"

# 2. Setup DNS and Repositories for Chroot
mkdir -p "${DESKTOP_STAGE}/etc/apk"
cp /etc/resolv.conf "${DESKTOP_STAGE}/etc/resolv.conf" 2>/dev/null || echo "nameserver 1.1.1.1" > "${DESKTOP_STAGE}/etc/resolv.conf"
cat << 'EOF' > "${DESKTOP_STAGE}/etc/apk/repositories"
https://dl-cdn.alpinelinux.org/alpine/v3.21/main
https://dl-cdn.alpinelinux.org/alpine/v3.21/community
EOF

# 3. Chroot and install Lean Linux Wayland Desktop + Fast Productivity Suite
# (Heavy apps like epiphany, abiword, gnumeric, evince, mpv, gimp, vlc are 1-click installable via feather-store)
echo " [*] Installing Lean Linux Wayland Desktop + Fast Productivity Suite..."
chroot "${DESKTOP_STAGE}" /bin/sh -c "
apk update
apk add --no-cache \
    labwc waybar swaybg wofi foot mako libnotify swaylock swayidle grim slurp wlr-randr brightnessctl wlsunset \
    wl-clipboard pipewire wireplumber pipewire-pulse pipewire-alsa pamixer pavucontrol \
    papirus-icon-theme font-jetbrains-mono font-dejavu adwaita-icon-theme \
    geany xfce4-taskmanager thunar mousepad galculator ristretto xarchiver \
    git nano vim curl htop iproute2 ca-certificates \
    weston weston-backend-drm weston-shell-desktop seatd mesa-dri-gallium vulkan-loader udev dbus \
    e2fsprogs sfdisk lsblk dosfstools grub grub-bios grub-efi efibootmgr iwd bluez doas espeak-ng alsa-utils shadow nftables cryptsetup
apk add --no-cache epiphany || apk add --no-cache netsurf || true
if [ "${ARCH}" = "x86_64" ]; then
    apk add --no-cache mesa-vulkan-intel mesa-vulkan-ati || true
fi
if [ "${WITH_FIRMWARE:-0}" = "1" ]; then
    apk add --no-cache linux-firmware-i915 linux-firmware-amdgpu linux-firmware-iwlwifi || true
fi
if [ \"${WITH_PLASMA:-1}\" = \"1\" ]; then
    echo ' [*] Installing KDE Plasma 6 (Wayland) Desktop Suite...'
    apk add --no-cache \
        plasma-desktop plasma-workspace kwin breeze dolphin konsole \
        elogind polkit-elogind kirigami qqc2-desktop-style || true
    if [ -f /etc/pam.d/su ] && ! grep -q pam_elogind.so /etc/pam.d/su; then
        echo '-session    optional    pam_elogind.so' >> /etc/pam.d/su
    fi
fi
"

# 3b. Compile FeatherOS AI Core & Native GTK3 Desktop Apps (feather-login, feather-assistant, feather-settings, feather-power, feather-store)
echo " [*] Compiling FeatherOS AI Core & Native GTK3 Desktop Suite..."
mkdir -p "${DESKTOP_STAGE}/tmp/feather-src" "${DESKTOP_STAGE}/usr/share/feather/models"
if [ "${WITH_DEFAULT_SLM:-0}" = "1" ]; then
    SLM_CACHE="/tmp/SmolLM2-135M-Instruct-Q4_K_M.gguf"
    SLM_URL="https://huggingface.co/bartowski/SmolLM2-135M-Instruct-GGUF/resolve/main/SmolLM2-135M-Instruct-Q4_K_M.gguf"
    if [ ! -s "${SLM_CACHE}" ]; then
        echo " [*] Downloading default offline SLM (SmolLM2-135M-Instruct-Q4_K_M.gguf)..."
        curl -fL --progress-bar "${SLM_URL}" -o "${SLM_CACHE}"
    fi
    cp "${SLM_CACHE}" "${DESKTOP_STAGE}/usr/share/feather/models/SmolLM2-135M-Instruct-Q4_K_M.gguf"
fi
cp "${ROOT_DIR}/src/ai-daemon/featherd.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/tools/feather-ai.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/tools/feather-capture.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-login.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-assistant.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-settings.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-power.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-store.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-apps.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-install-gui.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-welcome.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-net.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-monitor.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-auth.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-hud.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-control.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-oobe.c" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/include/feather/ai.h" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-theme.h" "${DESKTOP_STAGE}/tmp/feather-src/"
cp "${ROOT_DIR}/src/desktop/feather-ui.h" "${DESKTOP_STAGE}/tmp/feather-src/"

LLAMA_CACHE="${BUILD_DIR}/llama-cli"
MTMD_CACHE="${BUILD_DIR}/llama-mtmd-cli"
SERVER_CACHE="${BUILD_DIR}/llama-server"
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
if [ -x "${SERVER_CACHE}" ]; then
    echo " [*] Using cached musl llama-server from ${SERVER_CACHE}"
    cp "${SERVER_CACHE}" "${DESKTOP_STAGE}/usr/bin/llama-server"
    chmod +x "${DESKTOP_STAGE}/usr/bin/llama-server"
fi

if [ ! -x "${DESKTOP_STAGE}/usr/bin/llama-cli" ] || [ ! -x "${DESKTOP_STAGE}/usr/bin/llama-mtmd-cli" ] || [ ! -x "${DESKTOP_STAGE}/usr/bin/llama-server" ]; then
    echo " [*] Fetching llama.cpp source on host..."
    if [ ! -d "/tmp/llama.cpp" ]; then
        git clone --depth 1 https://github.com/ggml-org/llama.cpp.git /tmp/llama.cpp
    fi
    rm -rf "${DESKTOP_STAGE}/tmp/llama.cpp"
    cp -a /tmp/llama.cpp "${DESKTOP_STAGE}/tmp/llama.cpp"
fi

chroot "${DESKTOP_STAGE}" /bin/sh -c "
set -e
apk add --no-cache --virtual .feather-build gcc g++ musl-dev linux-headers gtk+3.0-dev pkgconf
GTK_FLAGS=\$(pkg-config --cflags --libs gtk+-3.0)
gcc -O2 -Wall -s /tmp/feather-src/featherd.c -o /usr/bin/featherd
gcc -O2 -Wall -s /tmp/feather-src/feather-ai.c -o /usr/bin/feather-ai
gcc -O2 -Wall -s /tmp/feather-src/feather-capture.c -o /usr/bin/feather-capture
gcc -O2 -Wall -s /tmp/feather-src/feather-login.c -o /usr/bin/feather-login \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-assistant.c -o /usr/bin/feather-assistant \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-settings.c -o /usr/bin/feather-settings \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-power.c -o /usr/bin/feather-power \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-store.c -o /usr/bin/feather-store \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-apps.c -o /usr/bin/feather-apps \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-install-gui.c -o /usr/bin/feather-install-gui \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-welcome.c -o /usr/bin/feather-welcome \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-net.c -o /usr/bin/feather-net \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-monitor.c -o /usr/bin/feather-monitor \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-auth.c -o /usr/bin/feather-auth \$GTK_FLAGS -lcrypt
gcc -O2 -Wall -s /tmp/feather-src/feather-hud.c -o /usr/bin/feather-hud \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-control.c -o /usr/bin/feather-control \$GTK_FLAGS
gcc -O2 -Wall -s /tmp/feather-src/feather-oobe.c -o /usr/bin/feather-oobe \$GTK_FLAGS
mkdir -p /usr/include/feather
cp -f /tmp/feather-src/ai.h /usr/include/feather/ai.h
cp -f /tmp/feather-src/feather-ui.h /usr/include/feather/ui.h
cp -f /tmp/feather-src/feather-theme.h /usr/include/feather/theme.h
chmod +x /usr/bin/feather*
chmod 4755 /usr/bin/feather-auth

# Configure default FeatherOS accounts (feather / feather, root / feather) + doas
id feather >/dev/null 2>&1 || useradd -m -s /bin/sh feather || adduser -D -s /bin/sh feather
for grp in wheel seat video audio input; do
    addgroup -S \$grp 2>/dev/null || true
    addgroup feather \$grp 2>/dev/null || true
done
mkdir -p /etc/doas.d
printf 'permit persist :wheel\npermit nopass :wheel cmd /sbin/reboot\npermit nopass :wheel cmd /sbin/reboot args -f\npermit nopass :wheel cmd /sbin/poweroff\npermit nopass :wheel cmd /sbin/poweroff args -f\n' > /etc/doas.d/feather.conf
cat << 'NFTEOF' > /etc/nftables.nft
#!/usr/sbin/nft -f
flush ruleset
table inet filter {
    chain input {
        type filter hook input priority 0; policy drop;
        iif lo accept
        ct state established,related accept
        ip protocol icmp accept
        ip6 nexthdr icmpv6 accept
    }
    chain forward {
        type filter hook forward priority 0; policy drop;
    }
    chain output {
        type filter hook output priority 0; policy accept;
    }
}
NFTEOF
mkdir -p /etc/sysctl.d
cat << 'SYSEOF' > /etc/sysctl.d/99-feather-hardening.conf
kernel.kptr_restrict = 2
kernel.dmesg_restrict = 1
fs.protected_hardlinks = 1
fs.protected_symlinks = 1
net.ipv4.conf.all.rp_filter = 1
net.ipv4.conf.default.rp_filter = 1
net.ipv4.icmp_echo_ignore_broadcasts = 1
SYSEOF
echo 'root:feather' | busybox chpasswd
echo 'feather:feather' | busybox chpasswd

if [ ! -x /usr/bin/llama-cli ] || [ ! -x /usr/bin/llama-mtmd-cli ] || [ ! -x /usr/bin/llama-server ]; then
    echo ' [*] Building llama-cli + llama-mtmd-cli + llama-server (llama.cpp musl)...'
    VULKAN_CMAKE='-DGGML_VULKAN=OFF'
    if [ "${WITH_VULKAN:-0}" = "1" ]; then
        apk add --no-cache --virtual .llama-build cmake make vulkan-loader-dev shaderc
        VULKAN_CMAKE='-DGGML_VULKAN=ON'
    else
        apk add --no-cache --virtual .llama-build cmake make
    fi
    cmake -S /tmp/llama.cpp -B /tmp/llama.cpp/build \
        -DCMAKE_BUILD_TYPE=Release \
        -DBUILD_SHARED_LIBS=OFF \
        -DGGML_NATIVE=OFF \
        -DGGML_OPENMP=OFF \
        \$VULKAN_CMAKE \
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
    if [ ! -x /usr/bin/llama-server ]; then
        cmake --build /tmp/llama.cpp/build --target llama-server -j\$(nproc)
        cp /tmp/llama.cpp/build/bin/llama-server /usr/bin/llama-serve
        strip /usr/bin/llama-server 2>/dev/null || true
        chmod +x /usr/bin/llama-serve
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
if [ -x "${DESKTOP_STAGE}/usr/bin/llama-server" ] && [ ! -f "${SERVER_CACHE}" ]; then
    cp "${DESKTOP_STAGE}/usr/bin/llama-server" "${SERVER_CACHE}"
fi

# Generate 3 layered 1280x720 FeatherOS mesh-aurora + geometric wave wallpapers
echo " [*] Generating FeatherOS layered mesh-aurora wallpapers..."
python3 - "${DESKTOP_STAGE}/usr/share/feather" << 'PYEOF'
import math, os, struct, sys, zlib
out_dir = sys.argv[1]
w, h = 1280, 720

def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff)

def make_wp(filename, base_top, base_bot, orb1, orb2, ribbon_rgb):
    # Precompute 1D coordinate arrays for fast vectorized-like Python rendering
    xs = [x / float(w - 1) for x in range(w)]
    sin_wave1 = [math.sin(x * 4.5 + 0.4) * 0.085 for x in xs]
    sin_wave2 = [math.cos(x * 3.1 - 0.8) * 0.065 for x in xs]
    dx1_sq = [(x - 0.78) ** 2 for x in xs]
    dx2_sq = [(x - 0.20) ** 2 for x in xs]
    dot_x = [1 if (x % 32 == 0) else 0 for x in range(w)]

    rows = []
    for y in range(h):
        ny = y / float(h - 1)
        br0 = base_top[0] + (base_bot[0] - base_top[0]) * ny
        bg0 = base_top[1] + (base_bot[1] - base_top[1]) * ny
        bb0 = base_top[2] + (base_bot[2] - base_top[2]) * ny
        dy1_sq = ((ny - 0.24) * 0.65) ** 2
        dy2_sq = ((ny - 0.80) * 0.65) ** 2
        dot_y = (y % 32 == 0)

        row = bytearray(1 + w * 3)
        idx = 1
        for x in range(w):
            g1 = math.exp(-(dx1_sq[x] + dy1_sq) * 6.5)
            g2 = math.exp(-(dx2_sq[x] + dy2_sq) * 5.2)

            # Layered aurora wave ribbons across the mid-lower canvas
            w1_dist = abs(ny - (0.56 + sin_wave1[x]))
            w2_dist = abs(ny - (0.64 + sin_wave2[x]))
            rib = math.exp(-(w1_dist * 26.0) ** 2) * 0.55 + math.exp(-(w2_dist * 34.0) ** 2) * 0.38

            # Subtle architectural dot-grid + fine diagonal sheen
            grid = 5.0 if (dot_y and dot_x[x]) else 0.0

            r = br0 + orb1[0] * g1 + orb2[0] * g2 + ribbon_rgb[0] * rib + grid
            g = bg0 + orb1[1] * g1 + orb2[1] * g2 + ribbon_rgb[1] * rib + grid
            b = bb0 + orb1[2] * g1 + orb2[2] * g2 + ribbon_rgb[2] * rib + grid * 1.4

            row[idx]     = 255 if r > 255 else (0 if r < 0 else int(r))
            row[idx + 1] = 255 if g > 255 else (0 if g < 0 else int(g))
            row[idx + 2] = 255 if b > 255 else (0 if b < 0 else int(b))
            idx += 3
        rows.append(bytes(row))

    raw = b"".join(rows)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 6))
        + chunk(b"IEND", b"")
    )
    with open(os.path.join(out_dir, filename), "wb") as f:
        f.write(png)

make_wp("wallpaper.png",          (7, 11, 22),  (11, 17, 34), (24, 92, 195), (68, 36, 138), (56, 152, 245))
make_wp("wallpaper-aurora.png",   (6, 16, 22),  (8, 24, 30),  (14, 138, 128), (18, 86, 168), (45, 212, 191))
make_wp("wallpaper-obsidian.png", (10, 10, 18), (15, 13, 26), (112, 52, 214), (168, 42, 116), (167, 139, 250))
PYEOF

# Install FeatherOS TUI Dashboard, OS Installer, Screenshot tool & branding
cp "${ROOT_DIR}/src/desktop/feather-tui" "${DESKTOP_STAGE}/usr/bin/feather-tui"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-tui"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-tui"

cp "${ROOT_DIR}/src/tools/feather-install" "${DESKTOP_STAGE}/usr/bin/feather-install"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-install"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-install"

cp "${ROOT_DIR}/src/tools/feather-screenshot" "${DESKTOP_STAGE}/usr/bin/feather-screenshot"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-screenshot"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-screenshot"

cp "${ROOT_DIR}/src/tools/feather-clip" "${DESKTOP_STAGE}/usr/bin/feather-clip"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-clip"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-clip"

cp "${ROOT_DIR}/src/tools/feather-snapshot" "${DESKTOP_STAGE}/usr/bin/feather-snapshot"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-snapshot"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-snapshot"

cp "${ROOT_DIR}/src/tools/feather-ota" "${DESKTOP_STAGE}/usr/bin/feather-ota"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-ota"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-ota"

cp "${ROOT_DIR}/src/tools/feather-rag" "${DESKTOP_STAGE}/usr/bin/feather-rag"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-rag"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-rag"
cp "${ROOT_DIR}/src/tools/feather-doctor" "${DESKTOP_STAGE}/usr/bin/feather-doctor"
sed -i 's/\r$//' "${DESKTOP_STAGE}/usr/bin/feather-doctor"
chmod +x "${DESKTOP_STAGE}/usr/bin/feather-doctor"

if [ -f "${ROOT_DIR}/src/userspace/etc/featheros-release" ]; then
    cp "${ROOT_DIR}/src/userspace/etc/featheros-release" "${DESKTOP_STAGE}/etc/featheros-release"
    cp "${ROOT_DIR}/src/userspace/etc/featheros-release" "${DESKTOP_STAGE}/etc/os-release"
fi
if [ -f "${ROOT_DIR}/src/userspace/etc/motd" ]; then
    cp "${ROOT_DIR}/src/userspace/etc/motd" "${DESKTOP_STAGE}/etc/motd"
fi

# 4. Configure Dark Linux GTK3 Theme (Papirus-Dark), mako, labwc, waybar, wofi & foot
mkdir -p "${DESKTOP_STAGE}/etc/gtk-3.0" \
         "${DESKTOP_STAGE}/etc/profile.d" \
         "${DESKTOP_STAGE}/etc/xdg/labwc" \
         "${DESKTOP_STAGE}/etc/xdg/waybar" \
         "${DESKTOP_STAGE}/etc/xdg/foot" \
         "${DESKTOP_STAGE}/etc/xdg/wofi" \
         "${DESKTOP_STAGE}/etc/xdg/mako" \
         "${DESKTOP_STAGE}/etc/xdg/weston" \
         "${DESKTOP_STAGE}/usr/share/applications"

# Dark Linux GTK3 defaults (Papirus-Dark icons + Adwaita Dark theme)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/gtk-3.0/settings.ini"
[Settings]
gtk-theme-name=Adwaita
gtk-icon-theme-name=Papirus-Dark
gtk-application-prefer-dark-theme=1
gtk-font-name=DejaVu Sans 10
gtk-cursor-theme-name=Adwaita
gtk-cursor-theme-size=24
EOF

# mako dark notification daemon config
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/mako/config"
font=DejaVu Sans 10
background-color=#141a2ce6
text-color=#e6edf7
border-color=#58a6ff
border-size=1
border-radius=8
padding=10,14
margin=12
default-timeout=4000
EOF

# Linux shell prompt
cat << 'EOF' > "${DESKTOP_STAGE}/etc/profile.d/featheros.sh"
export PS1='\[\e[1;36m\]${USER:-feather}@featheros\[\e[0m\]:\[\e[1;34m\]\w\[\e[0m\]\$ '
EOF

# foot Terminal dark Linux theme (JetBrains Mono)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/foot/foot.ini"
[main]
font=JetBrains Mono:size=10
pad=10x10

[colors]
background=0d111d
foreground=e6edf7
regular0=1c2336
regular1=ff7b72
regular2=3fb950
regular3=d29922
regular4=58a6ff
regular5=bc8cff
regular6=39c5cf
regular7=b1bac4
EOF

# .desktop launchers for wofi Applications Menu (standard Linux distro naming + Papirus icons)
cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-assistant.desktop"
[Desktop Entry]
Type=Application
Name=Feather AI
Comment=Local Neural Assistant & Screen Inspecto
Exec=/usr/bin/feather-assistant
Icon=applications-science
Categories=Utility;System;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-store.desktop"
[Desktop Entry]
Type=Application
Name=Software
Comment=Install and manage Linux applications
Exec=/usr/bin/feather-store
Icon=system-software-install
Categories=System;PackageManager;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-settings.desktop"
[Desktop Entry]
Type=Application
Name=Settings
Comment=Appearance, Display, Users, Network & System Info
Exec=/usr/bin/feather-settings
Icon=preferences-system
Categories=Settings;System;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-screenshot.desktop"
[Desktop Entry]
Type=Application
Name=Screenshot
Comment=Capture screen or selected region
Exec=/usr/bin/feather-screenshot region
Icon=applets-screenshoote
Categories=Utility;Graphics;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-clip.desktop"
[Desktop Entry]
Type=Application
Name=Clipboard
Comment=View and paste clipboard history
Exec=/usr/bin/feather-clip
Icon=edit-paste
Categories=Utility;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-ai-dashboard.desktop"
[Desktop Entry]
Type=Application
Name=AI Dashboard
Comment=System & Neural AI Terminal Dashboard
Exec=/usr/bin/foot -T "FeatherOS AI Dashboard" /usr/bin/feather-tui
Icon=utilities-terminal
Categories=System;Utility;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-installer.desktop"
[Desktop Entry]
Type=Application
Name=Install FeatherOS
Comment=Install FeatherOS onto a hard drive
Exec=/usr/bin/feather-install-gui
Icon=drive-harddisk
Categories=System;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-welcome.desktop"
[Desktop Entry]
Type=Application
Name=Welcome
Comment=FeatherOS 0.5 Welcome & Quick Tou
Exec=/usr/bin/feather-welcome
Icon=help-about
Categories=System;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-net.desktop"
[Desktop Entry]
Type=Application
Name=Network Manage
Comment=View interfaces, renew DHCP, and test connectivity
Exec=/usr/bin/feather-net
Icon=network-wired
Categories=System;Network;
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/applications/feather-monitor.desktop"
[Desktop Entry]
Type=Application
Name=AI & Resource Monito
Comment=Live CPU, RAM, zRAM, and featherd AI telemetry
Exec=/usr/bin/feather-monito
Icon=utilities-system-monito
Categories=System;
EOF

# Themed swaylock configuration (matches FeatherDark & wallpaper.png)
mkdir -p "${DESKTOP_STAGE}/etc/xdg/swaylock"
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/swaylock/config"
image=/usr/share/feather/wallpaper.png
scaling=fill
color=080c16
inside-color=0b101dCC
inside-clear-color=162038CC
inside-ver-color=1d4ed8CC
inside-wrong-color=7f293fCC
ring-color=3b82f6
ring-clear-color=38bdf8
ring-ver-color=60a5fa
ring-wrong-color=fb7185
key-hl-color=38bdf8
bs-hl-color=fb7185
text-color=f1f5f9
text-clear-color=7cc4ff
text-ver-color=ffffff
text-wrong-color=fda4af
separator-color=00000000
indicator-radius=88
indicator-thickness=8
EOF

# Thunar Custom Actions: Right-Click Feather AI & SmolVLM integration
mkdir -p "${DESKTOP_STAGE}/etc/xdg/Thunar"
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/Thunar/uca.xml"
<?xml version="1.0" encoding="UTF-8"?>
<actions>
<action>
  <icon>utilities-terminal</icon>
  <name>Ask Feather AI (Explain / Summarize)</name>
  <command>foot -T "Feather AI" sh -c 'echo "=== Feather AI Analysis: %n ==="; feather-ai "Summarize and explain this file:" &lt; %f; echo ""; printf "Press Enter to close..."; read _'</command>
  <description>Summarize or explain the selected file with local SLM</description>
  <patterns>*</patterns>
  <text-files/>
  <other-files/>
</action>
<action>
  <icon>image-x-generic</icon>
  <name>Inspect Image with SmolVLM</name>
  <command>foot -T "Feather AI Vision" sh -c 'echo "=== SmolVLM Inspection: %n ==="; feather-ai inspect %f; echo ""; printf "Press Enter to close..."; read _'</command>
  <description>Describe or inspect this image using local VLM</description>
  <patterns>*</patterns>
  <image-files/>
</action>
</actions>
EOF

# Shell AI helper (/etc/profile.d/feather-ai-hook.sh)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/profile.d/feather-ai-hook.sh"
# FeatherOS AI Terminal Helpers
why() {
  if [ "$#" -gt 0 ]; then
    /usr/bin/feather-ai "Explain why this command failed or what it means: $*"
  else
    /usr/bin/feather-ai "Diagnose recent system/shell errors"
  fi
}
alias ai-explain='why'
EOF

# Standardize upstream .desktop names to clean Linux distribution names
rename_desktop() {
    local file="${DESKTOP_STAGE}/usr/share/applications/$1"
    local new_name="$2"
    if [ -f "$file" ]; then
        sed -i "s/^Name=.*/Name=${new_name}/" "$file"
    fi
}
rename_desktop "foot.desktop" "Terminal"
rename_desktop "thunar.desktop" "Files"
rename_desktop "org.xfce.mousepad.desktop" "Text Editor"
rename_desktop "geany.desktop" "Code Editor"
rename_desktop "galculator.desktop" "Calculator"
rename_desktop "org.xfce.ristretto.desktop" "Image Viewer"
rename_desktop "xarchiver.desktop" "Archive Manager"
rename_desktop "xfce4-taskmanager.desktop" "System Monitor"
rename_desktop "org.pulseaudio.pavucontrol.desktop" "Sound Settings"

# Hide technical/duplicate entries from the main app launche
for hidden in foot-server.desktop footclient.desktop thunar-bulk-rename.desktop thunar-settings.desktop; do
    if [ -f "${DESKTOP_STAGE}/usr/share/applications/${hidden}" ]; then
        echo "NoDisplay=true" >> "${DESKTOP_STAGE}/usr/share/applications/${hidden}"
    fi
done

# labwc autostart (wallpaper + PipeWire audio + clipboard watcher + mako + waybar)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/labwc/autostart"
[ -f /etc/feather-keymap ] && . /etc/feather-keymap && export XKB_DEFAULT_LAYOUT
[ -f /etc/feather-tz ] && . /etc/feather-tz && export TZ
export WEBKIT_DISABLE_DMABUF_RENDERER=1
export WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
export GSK_RENDERER=cairo
swaybg -i /usr/share/feather/wallpaper.png -m fill >/dev/null 2>&1 &
pipewire >/tmp/pipewire.log 2>&1 &
sleep 0.3
pipewire-pulse >/dev/null 2>&1 &
wireplumber >/dev/null 2>&1 &
wl-paste --type text --watch /usr/bin/feather-clip watch >/dev/null 2>&1 &
mako -c /etc/xdg/mako/config >/dev/null 2>&1 &
waybar -c /etc/xdg/waybar/config.jsonc -s /etc/xdg/waybar/style.css >/tmp/waybar.log 2>&1 &
swayidle -w timeout 300 'swaylock -f' before-sleep 'swaylock -f' >/dev/null 2>&1 &
[ ! -f /etc/feather-oobe-done ] && [ ! -f /tmp/feather-oobe-done ] && /usr/bin/feather-oobe >/dev/null 2>&1 &
[ ! -f "$HOME/.config/featheros/no-welcome" ] && /usr/bin/feather-welcome >/dev/null 2>&1 &
EOF
chmod +x "${DESKTOP_STAGE}/etc/xdg/labwc/autostart"

# labwc rc.xml (classic Linux window decorations, Alt+Tab, Super shortcuts, Lock, Screenshots)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/labwc/rc.xml"
<?xml version="1.0"?>
<labwc_config>
  <core>
    <decoration>server</decoration>
  </core>
  <desktops>
    <number>4</number>
  </desktops>
  <theme>
    <name>FeatherDark</name>
    <cornerRadius>6</cornerRadius>
    <font name="DejaVu Sans" size="10" />
  </theme>
  <keyboard>
    <default />
    <keybind key="W-space">
      <action name="Execute" command="sh -c 'pkill -x feather-hud || feather-hud'" />
    </keybind>
    <keybind key="W-a">
      <action name="Execute" command="feather-assistant" />
    </keybind>
    <keybind key="W-c">
      <action name="Execute" command="sh -c 'pkill -x feather-control || feather-control'" />
    </keybind>
    <keybind key="W-S-slash">
      <action name="Execute" command="feather-settings --shortcuts" />
    </keybind>
    <keybind key="W-Return">
      <action name="Execute" command="foot" />
    </keybind>
    <keybind key="W-d">
      <action name="Execute" command="sh -c 'pkill -x feather-apps || feather-apps'" />
    </keybind>
    <keybind key="W-k">
      <action name="Execute" command="sh -c 'pkill -x feather-apps || feather-apps'" />
    </keybind>
    <keybind key="W-e">
      <action name="Execute" command="thunar" />
    </keybind>
    <keybind key="W-l">
      <action name="Execute" command="swaylock -f" />
    </keybind>
    <keybind key="W-1">
      <action name="GoToDesktop" to="1" />
      <action name="Execute" command="notify-send -t 900 'FeatherOS' 'Workspace 1'" />
    </keybind>
    <keybind key="W-2">
      <action name="GoToDesktop" to="2" />
      <action name="Execute" command="notify-send -t 900 'FeatherOS' 'Workspace 2'" />
    </keybind>
    <keybind key="W-3">
      <action name="GoToDesktop" to="3" />
      <action name="Execute" command="notify-send -t 900 'FeatherOS' 'Workspace 3'" />
    </keybind>
    <keybind key="W-4">
      <action name="GoToDesktop" to="4" />
      <action name="Execute" command="notify-send -t 900 'FeatherOS' 'Workspace 4'" />
    </keybind>
    <keybind key="W-Left">
      <action name="SnapToEdge" direction="left" />
    </keybind>
    <keybind key="W-Right">
      <action name="SnapToEdge" direction="right" />
    </keybind>
    <keybind key="W-Up">
      <action name="ToggleMaximize" />
    </keybind>
    <keybind key="W-f">
      <action name="ToggleFullscreen" />
    </keybind>
    <keybind key="W-S-Left">
      <action name="GoToDesktop" to="left" />
    </keybind>
    <keybind key="W-S-Right">
      <action name="GoToDesktop" to="right" />
    </keybind>
    <keybind key="XF86AudioRaiseVolume">
      <action name="Execute" command="sh -c 'pamixer -i 5; notify-send -t 900 Volume $(pamixer --get-volume-human)'" />
    </keybind>
    <keybind key="XF86AudioLowerVolume">
      <action name="Execute" command="sh -c 'pamixer -d 5; notify-send -t 900 Volume $(pamixer --get-volume-human)'" />
    </keybind>
    <keybind key="XF86AudioMute">
      <action name="Execute" command="sh -c 'pamixer -t; notify-send -t 900 Volume $(pamixer --get-volume-human)'" />
    </keybind>
    <keybind key="W-v">
      <action name="Execute" command="feather-clip" />
    </keybind>
    <keybind key="Print">
      <action name="Execute" command="feather-screenshot full" />
    </keybind>
    <keybind key="S-Print">
      <action name="Execute" command="feather-screenshot region" />
    </keybind>
    <keybind key="A-F4">
      <action name="Close" />
    </keybind>
    <keybind key="A-Tab">
      <action name="NextWindow" />
    </keybind>
  </keyboard>
</labwc_config>
EOF

# labwc right-click desktop menu (standard Linux distribution naming)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/labwc/menu.xml"
<?xml version="1.0" encoding="UTF-8"?>
<openbox_menu>
  <menu id="root-menu" label="FeatherOS">
    <item label="Applications (Super+D)">
      <action name="Execute" command="sh -c 'pkill -x feather-apps || feather-apps'" />
    </item>
    <item label="Feather AI (Super+Space)">
      <action name="Execute" command="feather-assistant" />
    </item>
    <item label="Software">
      <action name="Execute" command="feather-store" />
    </item>
    <separator />
    <item label="Terminal">
      <action name="Execute" command="foot" />
    </item>
    <item label="Files">
      <action name="Execute" command="thunar" />
    </item>
    <item label="Text Editor">
      <action name="Execute" command="mousepad" />
    </item>
    <item label="Code Editor">
      <action name="Execute" command="geany" />
    </item>
    <separator />
    <menu id="util-menu" label="Accessories &amp; Media">
      <item label="Calculator">
        <action name="Execute" command="galculator" />
      </item>
      <item label="Image Viewer">
        <action name="Execute" command="ristretto" />
      </item>
      <item label="Archive Manager">
        <action name="Execute" command="xarchiver" />
      </item>
      <item label="Screenshot">
        <action name="Execute" command="feather-screenshot region" />
      </item>
      <item label="Clipboard (Super+V)">
        <action name="Execute" command="feather-clip" />
      </item>
    </menu>
    <menu id="sys-menu" label="System">
      <item label="Settings">
        <action name="Execute" command="feather-settings" />
      </item>
      <item label="System Monitor">
        <action name="Execute" command="xfce4-taskmanager" />
      </item>
      <item label="Sound Settings">
        <action name="Execute" command="pavucontrol" />
      </item>
      <item label="AI Dashboard">
        <action name="Execute" command="foot -T 'FeatherOS AI Dashboard' /usr/bin/feather-tui" />
      </item>
      <item label="Install FeatherOS">
        <action name="Execute" command="foot -T 'Install FeatherOS' /usr/bin/feather-install" />
      </item>
    </menu>
    <separator />
    <item label="Lock Screen (Super+L)">
      <action name="Execute" command="swaylock -f -c 0b0f1c -i /usr/share/feather/wallpaper.png" />
    </item>
    <item label="Power &amp; Session...">
      <action name="Execute" command="feather-power" />
    </item>
  </menu>
</openbox_menu>
EOF

# labwc dark window titlebar theme
mkdir -p "${DESKTOP_STAGE}/usr/share/themes/FeatherDark/openbox-3"
cat << 'EOF' > "${DESKTOP_STAGE}/usr/share/themes/FeatherDark/openbox-3/themerc"
border.width: 1
padding.height: 6
window.active.title.bg.color: #0e1424
window.active.label.text.color: #f1f5f9
window.active.button.unpressed.image.color: #94a3b8
window.active.border.color: #3b82f6
window.inactive.title.bg.color: #080c16
window.inactive.label.text.color: #64748b
window.inactive.button.unpressed.image.color: #475569
window.inactive.border.color: #1e293b
menu.items.bg.color: #0f172a
menu.items.text.color: #e2e8f0
menu.items.active.bg.color: #2563eb
menu.items.active.text.color: #ffffff
menu.separator.color: #1e293b
EOF

# wofi dark Linux launcher config + style (with Papirus app icons, Esc & toggle close)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/wofi/config"
width=520
height=420
allow_images=true
image_size=24
insensitive=true
key_exit=Escape
prompt=Search applications... (Esc to close)
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/wofi/style.css"
window {
    background-color: #121728;
    border: 1px solid #354770;
    border-radius: 10px;
    font-family: "DejaVu Sans", sans-serif;
    font-size: 13px;
}
#input {
    margin: 10px;
    padding: 8px 12px;
    background-color: #0b0f1c;
    color: #f0f4ff;
    border: 1px solid #2e3e63;
    border-radius: 6px;
}
#outer-box { margin: 6px; }
#entry { padding: 8px 12px; border-radius: 6px; color: #dbe5f7; }
#entry:selected { background-color: #264378; color: #ffffff; }
#img { margin-right: 10px; }
EOF

# waybar unified Windows/KDE-style bottom taskbar
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/waybar/config.jsonc"
{
  "layer": "top",
  "position": "bottom",
  "height": 42,
  "modules-left": ["custom/apps", "custom/ai", "custom/browser", "custom/files", "custom/term", "custom/web", "custom/workspaces"],
  "modules-center": ["wlr/taskbar"],
  "modules-right": ["cpu", "memory", "network", "custom/volume", "custom/control", "custom/settings", "clock", "custom/power"],

  "custom/apps": {
    "format": " ❖ Start ",
    "tooltip-format": "Start Menu & Command Palette (Super+D)",
    "on-click": "sh -c 'pkill -x feather-apps || feather-apps'"
  },
  "custom/browser": {
    "format": " 🌐 ",
    "tooltip-format": "Web Browser (epiphany)",
    "on-click": "sh -c 'WEBKIT_DISABLE_DMABUF_RENDERER=1 WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 GSK_RENDERER=cairo epiphany >/tmp/browser.log 2>&1 || netsurf || feather-store'"
  },
  "custom/workspaces": {
    "format": " 1·2·3·4 ",
    "tooltip-format": "Virtual Workspaces (Super+1..4 or Super+Left/Right)",
    "on-click": "notify-send -t 1200 'Workspaces' 'Press Super+1..4 (or Super+Left/Right) to switch'"
  },
  "custom/web": {
    "format": " 📦 ",
    "tooltip-format": "FeatherOS Software Center",
    "on-click": "feather-store"
  },
  "custom/term": {
    "format": " >_ ",
    "tooltip-format": "Terminal (Super+Return)",
    "on-click": "foot"
  },
  "custom/files": {
    "format": " 📁 ",
    "tooltip-format": "File Manager (Super+E)",
    "on-click": "thunar"
  },
  "custom/ai": {
    "format": " ✦ AI ",
    "tooltip-format": "Feather AI Assistant (Super+Space)",
    "on-click": "feather-assistant"
  },
  "wlr/taskbar": {
    "format": "{icon} {name}",
    "icon-size": 16,
    "max-length": 20,
    "on-click": "activate",
    "on-click-middle": "close"
  },
  "clock": {
    "format": "{:%a %b %d   %H:%M}",
    "tooltip-format": "<tt><small>{calendar}</small></tt>"
  },
  "cpu": {
    "format": "CPU {usage}%",
    "interval": 2,
    "tooltip-format": "Click to open AI & Resource Monitor",
    "on-click": "feather-monitor"
  },
  "memory": {
    "format": "RAM {percentage}%",
    "interval": 3,
    "tooltip-format": "Click to open AI & Resource Monitor",
    "on-click": "feather-monitor"
  },
  "battery": {
    "format": "BAT {capacity}%",
    "format-charging": "CHG {capacity}%",
    "interval": 15
  },
  "network": {
    "format-ethernet": "NET {ipaddr}",
    "format-disconnected": "NET off",
    "tooltip-format": "Click to open Network Manager",
    "on-click": "feather-net"
  },
  "custom/dnd": {
    "exec": "makoctl mode 2>/dev/null | grep -q do-not-disturb && echo 'DND' || echo 'Bell'",
    "interval": 2,
    "tooltip-format": "Toggle Do Not Disturb (mako)",
    "on-click": "makoctl mode -t do-not-disturb"
  },
  "custom/volume": {
    "exec": "pamixer --get-volume-human 2>/dev/null | sed 's/^/Vol /' || echo 'Vol --'",
    "interval": 2,
    "tooltip-format": "Click: Mute/Unmute | Right-Click: Audio Mixer",
    "on-click": "sh -c 'pamixer -t && notify-send -t 900 Volume $(pamixer --get-volume-human)'",
    "on-click-right": "pavucontrol"
  },
  "custom/clip": {
    "format": " Clip ",
    "tooltip-format": "Clipboard History (Super+V)",
    "on-click": "feather-clip"
  },
  "custom/shot": {
    "format": " 📷 ",
    "tooltip-format": "Screenshot Region (Shift+Print)",
    "on-click": "feather-screenshot region"
  },
  "custom/settings": {
    "format": " ⚙ ",
    "tooltip-format": "FeatherOS Settings",
    "on-click": "feather-settings"
  },
  "custom/control": {
    "format": " ✦ Control ",
    "tooltip-format": "Quick Control Center & Notifications (Super+C)",
    "on-click": "sh -c 'pkill -x feather-control || feather-control'"
  },
  "custom/power": {
    "format": " ⏻ Power ",
    "tooltip-format": "Lock, Log Out, Restart & Shut Down",
    "on-click": "feather-power"
  }
}
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/waybar/style.css"
* {
    font-family: "Inter", "DejaVu Sans", sans-serif;
    font-size: 12px;
    border: none;
    min-height: 0;
}
window#waybar {
    background-color: rgba(10, 15, 28, 0.90);
    color: #e6edf7;
    border-top: 1px solid rgba(148, 163, 184, 0.22);
}
#custom-apps {
    background-color: #2563eb;
    color: #ffffff;
    font-weight: bold;
    border-radius: 7px;
    margin: 4px 4px 4px 8px;
    padding: 0 10px;
}
#custom-workspaces, #custom-browser, #custom-web, #custom-term, #custom-files, #custom-ai, #custom-volume, #custom-clip, #custom-dnd, #custom-shot, #custom-control, #custom-settings {
    background-color: rgba(255, 255, 255, 0.06);
    color: #dbe6f7;
    border-radius: 7px;
    margin: 4px 2px;
    padding: 0 8px;
}
#custom-ai {
    color: #38bdf8;
    font-weight: bold;
}
#custom-workspaces:hover, #custom-web:hover, #custom-term:hover, #custom-files:hover, #custom-ai:hover, #custom-apps:hover, #custom-volume:hover, #custom-clip:hover, #custom-dnd:hover, #custom-shot:hover, #custom-settings:hover {
    background-color: rgba(56, 189, 248, 0.22);
}
#taskbar button {
    padding: 0 10px;
    margin: 4px 2px;
    color: #94a3b8;
    background-color: rgba(255, 255, 255, 0.04);
    border-radius: 7px;
}
#taskbar button.active {
    background-color: rgba(37, 99, 235, 0.34);
    color: #ffffff;
    font-weight: bold;
}
#clock {
    font-weight: bold;
    color: #f8fafc;
    padding: 0 12px;
}
#cpu, #memory, #network {
    font-family: "JetBrains Mono", "DejaVu Sans Mono", monospace;
    font-size: 11px;
    padding: 0 8px;
    color: #94a3b8;
}
#custom-power {
    background-color: rgba(255, 107, 107, 0.16);
    color: #ff9c94;
    border-radius: 5px;
    margin: 4px 8px 4px 4px;
    padding: 0 8px;
    font-weight: bold;
}
#custom-power:hover {
    background-color: rgba(255, 107, 107, 0.35);
    color: #ffffff;
}
EOF

# Bottom Floating App Dock (Waybar bottom layer)
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/waybar/dock.jsonc"
{
  "layer": "top",
  "position": "bottom",
  "height": 42,
  "margin-bottom": 8,
  "modules-center": ["custom/d_apps", "custom/d_web", "custom/d_files", "custom/d_term", "custom/d_store", "custom/d_ai", "custom/d_settings", "custom/d_power"],
  "custom/d_apps":     { "format": " ❖ Apps ",     "on-click": "sh -c 'pkill -x feather-apps || feather-apps'" },
  "custom/d_web":      { "format": " 🌐 Web ",     "on-click": "sh -c 'WEBKIT_DISABLE_DMABUF_RENDERER=1 WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 GSK_RENDERER=cairo epiphany >/tmp/browser.log 2>&1 || netsurf || feather-store'" },
  "custom/d_files":    { "format": " 📁 Files ",   "on-click": "thunar" },
  "custom/d_term":     { "format": " >_ Term ",    "on-click": "foot" },
  "custom/d_store":    { "format": " 📦 Software ","on-click": "feather-store" },
  "custom/d_ai":       { "format": " ✦ FeatherAI ","on-click": "feather-assistant" },
  "custom/d_settings": { "format": " ⚙ Settings ", "on-click": "feather-settings" },
  "custom/d_power":    { "format": " ⏻ Power ",    "on-click": "feather-power" }
}
EOF

cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/waybar/dock.css"
* {
    font-family: "Inter", "DejaVu Sans", sans-serif;
    font-size: 12px;
    border: none;
}
window#waybar {
    background-color: rgba(8, 12, 22, 0.86);
    border: 1px solid rgba(124, 196, 255, 0.24);
    border-radius: 14px;
    padding: 0 8px;
}
#custom-d_apps, #custom-d_web, #custom-d_files, #custom-d_term, #custom-d_store, #custom-d_ai, #custom-d_settings, #custom-d_power {
    background-color: rgba(255, 255, 255, 0.06);
    color: #e6edf7;
    border-radius: 10px;
    margin: 5px 4px;
    padding: 0 10px;
    font-weight: bold;
}
#custom-d_apps { background-color: #2563eb; color: #ffffff; }
#custom-d_ai   { color: #38bdf8; }
#custom-d_apps:hover, #custom-d_files:hover, #custom-d_term:hover, #custom-d_store:hover, #custom-d_ai:hover, #custom-d_settings:hover {
    background-color: rgba(56, 189, 248, 0.24);
    color: #ffffff;
}
EOF

# 4b. Minimal Weston config for the Graphical Login Manager screen
cat << 'EOF' > "${DESKTOP_STAGE}/etc/xdg/weston/login.ini"
[core]
backend=drm-backend.so
shell=desktop-shell.so
idle-time=0

[shell]
panel-position=none
background-image=/usr/share/feather/wallpaper.png
background-type=scale-crop
background-color=0xff0b0e1a
locking=false
animation=none
cursor-theme=Adwaita
cursor-size=24
EOF

# 5. Create Desktop /init (with Graphical Login Manager loop)
cat << 'EOF' > "${DESKTOP_STAGE}/init"
#!/bin/sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root
export XDG_RUNTIME_DIR=/run/user/0
export GDK_BACKEND=wayland

mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev
mkdir -p /dev/pts /dev/shm /run /tmp /var/log /mnt/feathe
mount -t devpts devpts /dev/pts
mount -t tmpfs tmpfs /dev/shm
mount -t tmpfs tmpfs /run
mount -t tmpfs tmpfs /tmp
mkdir -p /run/user/0 /run/feathe
chmod 0700 /run/user/0

# Configure zRAM compressed swap (512 MB LZ4) if available
if [ -e /sys/block/zram0/disksize ]; then
    echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
    echo 536870912 > /sys/block/zram0/disksize 2>/dev/null || true
    mkswap /dev/zram0 >/dev/null 2>&1 && swapon /dev/zram0 2>/dev/null || true
fi

# Mount persistent VirtIO data / installed disk if not already mounted by SquashFS boot initramfs
if [ -d /mnt/feather/models ] || [ -d /mnt/feather/home ]; then
    mkdir -p /mnt/feather/models /mnt/feather/home
    rm -rf /usr/share/feather/models
    ln -sf /mnt/feather/models /usr/share/feather/models
    ln -sf /mnt/feather/home /root/persistent
    echo " [*] Persistent VirtIO storage active at /mnt/feather (OverlayFS)"
else
    for dev in /dev/vda1 /dev/vdb1 /dev/vda /dev/vdb; do
        if [ -b "$dev" ] && mount -t ext4 "$dev" /mnt/feather 2>/dev/null; then
            mkdir -p /mnt/feather/models /mnt/feather/home
            rm -rf /usr/share/feather/models
            ln -sf /mnt/feather/models /usr/share/feather/models
            ln -sf /mnt/feather/home /root/persistent
            echo " [*] Mounted persistent VirtIO disk ($dev -> /mnt/feather)"
            break
        fi
    done
fi

# Bring up VirtIO networking (loopback + DHCP on eth0)
ip link set lo up 2>/dev/null || true
if ip link show eth0 >/dev/null 2>&1; then
    ip link set eth0 up 2>/dev/null || true
    udhcpc -i eth0 -b -q >/var/log/udhcpc.log 2>&1 &
fi
[ -s /etc/resolv.conf ] || echo "nameserver 1.1.1.1" > /etc/resolv.conf

# Start udev, seatd, D-Bus machine-id, and FeatherOS AI Daemon (featherd)
/sbin/udevd --daemon 2>/dev/null || true
udevadm trigger 2>/dev/null || true
dbus-uuidgen --ensure 2>/dev/null || true
[ -f /var/lib/dbus/machine-id ] && [ ! -f /etc/machine-id ] && cp -f /var/lib/dbus/machine-id /etc/machine-id 2>/dev/null || true
mkdir -p /run/dbus
/usr/bin/dbus-daemon --system --nofork >/tmp/dbus-system.log 2>&1 &
sleep 0.3
if [ -x /usr/libexec/elogind/elogind ]; then
    /usr/libexec/elogind/elogind --daemon >/tmp/elogind.log 2>&1 || true
elif [ -x /sbin/elogind ]; then
    /sbin/elogind --daemon >/tmp/elogind.log 2>&1 || true
fi
if [ -x /usr/bin/seatd ]; then
    /usr/bin/seatd -g seat -u root >/var/log/seatd.log 2>&1 &
    sleep 1
fi
if [ -x /usr/bin/featherd ]; then
    /usr/bin/featherd >/var/log/featherd.log 2>&1 &
fi
command -v nft >/dev/null 2>&1 && [ -f /etc/nftables.nft ] && nft -f /etc/nftables.nft 2>/dev/null || true
[ -f /etc/sysctl.d/99-feather-hardening.conf ] && sysctl -p /etc/sysctl.d/99-feather-hardening.conf >/dev/null 2>&1 || true

hostname featheros

echo "=========================================================="
echo "  FeatherOS v1.0: Graphical Login Manager + Wayland AI   "
echo "=========================================================="

# Login Manager -> Desktop Session loop
while true; do
    rm -f /run/feather/session

    # Phase 1: Graphical Wayland Login Screen (feather-login)
    /usr/bin/weston --config=/etc/xdg/weston/login.ini --backend=drm-backend.so --use-pixman --socket=feather-login --log=/var/log/weston-login.log &
    LOGIN_WPID=$!

    i=0
    while [ ! -S /run/user/0/feather-login ] && [ $i -lt 300 ] && kill -0 $LOGIN_WPID 2>/dev/null; do
        sleep 0.1
        i=$((i + 1))
    done

    if [ -S /run/user/0/feather-login ]; then
        sleep 0.5
        WAYLAND_DISPLAY=feather-login GDK_BACKEND=wayland dbus-run-session -- /usr/bin/feather-login
    fi

    kill $LOGIN_WPID 2>/dev/null || true
    wait $LOGIN_WPID 2>/dev/null || true

    # Phase 2: Handle authenticated session
    if [ ! -f /run/feather/session ]; then
        echo "Login screen exited without session. Dropping to rescue shell..."
        /bin/sh
        continue
    fi

    . /run/feather/session
    echo " [*] Authenticated as '${FEATHER_USER}' (session: ${FEATHER_SESSION})"

    case "${FEATHER_SESSION}" in
        reboot)
            sync
            reboot -f
            ;;
        poweroff)
            sync
            poweroff -f
            ;;
        console)
            /bin/sh
            ;;
        plasma)
            F_UID=$(id -u "${FEATHER_USER}" 2>/dev/null || echo 0)
            F_HOME="/home/${FEATHER_USER}"
            [ "${F_UID}" -eq 0 ] && F_HOME="/root"
            mkdir -p "/run/user/${F_UID}" "${F_HOME}"
            chown -R "${FEATHER_USER}:${FEATHER_USER}" "/run/user/${F_UID}" "${F_HOME}" 2>/dev/null || true
            chmod 700 "/run/user/${F_UID}" 2>/dev/null || true
            if [ -x /usr/bin/startplasma-wayland ]; then
                su -s /bin/sh "${FEATHER_USER}" -c "export USER='${FEATHER_USER}' LOGNAME='${FEATHER_USER}' HOME='${F_HOME}' XDG_RUNTIME_DIR='/run/user/${F_UID}' XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=KDE LIBSEAT_BACKEND=seatd LIBGL_ALWAYS_SOFTWARE=1 KWIN_COMPOSE=Q WLR_NO_HARDWARE_CURSORS=1; dbus-run-session -- /usr/bin/startplasma-wayland >/tmp/plasma-${FEATHER_USER}.log 2>&1"
                if [ $? -ne 0 ]; then
                    echo " [!] startplasma-wayland exited; trying direct kwin_wayland + plasmashell..."
                    cat "/tmp/plasma-${FEATHER_USER}.log" | tail -n 15 || true
                    su -s /bin/sh "${FEATHER_USER}" -c "export USER='${FEATHER_USER}' LOGNAME='${FEATHER_USER}' HOME='${F_HOME}' XDG_RUNTIME_DIR='/run/user/${F_UID}' XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=KDE LIBSEAT_BACKEND=seatd LIBGL_ALWAYS_SOFTWARE=1 KWIN_COMPOSE=Q WLR_NO_HARDWARE_CURSORS=1; dbus-run-session -- /usr/bin/kwin_wayland --exit-with-session='/usr/bin/plasmashell' >/tmp/kwin-${FEATHER_USER}.log 2>&1"
                fi
            else
                su -s /bin/sh "${FEATHER_USER}" -c "export USER='${FEATHER_USER}' LOGNAME='${FEATHER_USER}' HOME='${F_HOME}' XDG_RUNTIME_DIR='/run/user/${F_UID}' WLR_RENDERER=pixman WLR_NO_HARDWARE_CURSORS=1 XCURSOR_THEME=Adwaita XCURSOR_SIZE=24; dbus-run-session -- /usr/bin/labwc -C /etc/xdg/labwc >/tmp/labwc-${FEATHER_USER}.log 2>&1"
            fi
            ;;
        *)
            F_UID=$(id -u "${FEATHER_USER}" 2>/dev/null || echo 0)
            F_HOME="/home/${FEATHER_USER}"
            [ "${F_UID}" -eq 0 ] && F_HOME="/root"
            mkdir -p "/run/user/${F_UID}" "${F_HOME}"
            chown -R "${FEATHER_USER}:${FEATHER_USER}" "/run/user/${F_UID}" "${F_HOME}" 2>/dev/null || true
            chmod 700 "/run/user/${F_UID}" 2>/dev/null || true
            if [ "${F_UID}" -eq 0 ]; then
                export USER="root" LOGNAME="root" HOME="/root" XDG_RUNTIME_DIR="/run/user/0"
                export WLR_RENDERER=pixman WLR_NO_HARDWARE_CURSORS=1 XCURSOR_THEME=Adwaita XCURSOR_SIZE=24
                dbus-run-session -- /usr/bin/labwc -C /etc/xdg/labwc >/var/log/labwc.log 2>&1
            else
                su -s /bin/sh "${FEATHER_USER}" -c "export USER='${FEATHER_USER}' LOGNAME='${FEATHER_USER}' HOME='${F_HOME}' XDG_RUNTIME_DIR='/run/user/${F_UID}' WLR_RENDERER=pixman WLR_NO_HARDWARE_CURSORS=1 XCURSOR_THEME=Adwaita XCURSOR_SIZE=24; dbus-run-session -- /usr/bin/labwc -C /etc/xdg/labwc >/tmp/labwc-${FEATHER_USER}.log 2>&1"
            fi
            ;;
    esac
done
EOF
chmod +x "${DESKTOP_STAGE}/init"

# 6. Build LZ4 SquashFS Rootfs + Tiny Boot Initramfs (~1 MB, boots in ~5-10s!)
SQUASH_OUT="${BUILD_DIR}/featheros-root.squashfs"
if ! command -v mksquashfs >/dev/null 2>&1; then
    echo " [*] Installing squashfs-tools..."
    apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq squashfs-tools >/dev/null
fi

echo " [*] Packing ZSTD SquashFS rootfs into ${SQUASH_OUT}..."
mksquashfs "${DESKTOP_STAGE}" "${SQUASH_OUT}" -comp zstd -Xcompression-level 15 -noappend -no-progress >/dev/null

# Build tiny ~1 MB SquashFS+OverlayFS boot initramfs
bash "${SCRIPT_DIR}/build_boot_initramfs.sh"

SIZE_MB=$(du -m "${SQUASH_OUT}" | cut -f1)
echo "=========================================================="
echo " [✓] FeatherOS SquashFS Rootfs successfully built!"
echo " [✓] SquashFS : ${SQUASH_OUT} (${SIZE_MB} MB)"
echo " [✓] Boot RD  : ${BUILD_DIR}/boot_initramfs.cpio.gz"
echo "=========================================================="
