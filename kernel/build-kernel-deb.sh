#!/usr/bin/env bash
# Build FeatherOS Linux 7.3.4 as a Debian .deb package (linux-image-7.3.4-featheros)
# Stage compilation on native Linux ext4 (/var/tmp/feather_kdeb) so WSL 9P/NTFS I/O never bottlenecks.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
KVER="7.3.4"
LOCALVER="-featheros"
WORK_DIR="/var/tmp/feather_kdeb"
DEB_OUT="${SCRIPT_DIR}/debs"
TARBALL_URL="https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-${KVER}.tar.xz"
TARBALL="${WORK_DIR}/linux-${KVER}.tar.xz"
KSRC="${WORK_DIR}/linux-${KVER}"

mkdir -p "${WORK_DIR}" "${DEB_OUT}"

for tool in gcc make bison flex bc dpkg-deb tar xz curl; do
    if ! command -v "${tool}" >/dev/null 2>&1; then
        echo " [!] Missing ${tool}. Install host build tools first:"
        echo "     sudo apt-get update && sudo apt-get install -y build-essential bc bison flex libelf-dev libdw-dev libssl-dev dwarves debhelper rsync kmod cpio xz-utils curl"
        exit 1
    fi
done

if [ ! -f "${KSRC}/scripts/Kbuild.include" ]; then
    rm -rf "${KSRC}" "${KSRC}.tmp"
    if [ ! -f "${TARBALL}" ] || ! xz -t "${TARBALL}" >/dev/null 2>&1; then
        rm -f "${TARBALL}"
        echo " [*] Downloading Linux ${KVER} source..."
        curl -fL --retry 3 "${TARBALL_URL}" -o "${TARBALL}"
    fi
    echo " [*] Extracting Linux ${KVER} into ${KSRC}..."
    mkdir -p "${KSRC}.tmp"
    tar -xf "${TARBALL}" -C "${KSRC}.tmp"
    rm -rf "${KSRC}"
    mv -T "${KSRC}.tmp/linux-${KVER}" "${KSRC}"
    rmdir "${KSRC}.tmp" 2>/dev/null || true
fi

cd "${KSRC}"
echo " [*] Configuring Linux ${KVER}${LOCALVER} with FeatherOS + Debian systemd/dracut fragments..."
make x86_64_defconfig
./scripts/kconfig/merge_config.sh -m .config \
    "${SCRIPT_DIR}/kernel-featheros.config" \
    "${SCRIPT_DIR}/kernel-featheros-debian.config"
scripts/config --set-str CONFIG_LOCALVERSION "${LOCALVER}"
# Enable BTF for CO-RE eBPF when pahole is available; otherwise keep build fast
if command -v pahole >/dev/null 2>&1; then
    scripts/config --enable CONFIG_DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT --enable CONFIG_DEBUG_INFO_REDUCED --enable CONFIG_DEBUG_INFO_BTF
else
    scripts/config --disable CONFIG_DEBUG_INFO --enable CONFIG_DEBUG_INFO_NONE
fi
make olddefconfig

NPROC="$(nproc 2>/dev/null || echo 4)"
echo " [*] Building Debian kernel .deb with ${NPROC} threads (bindeb-pkg)..."
KDEB_PKGVERSION="7.3.4-featheros1" make -j"${NPROC}" bindeb-pkg

rm -f "${DEB_OUT}"/linux-image-*featheros*.deb
cp -f "${WORK_DIR}"/linux-image-*featheros*.deb "${DEB_OUT}/"
# Normalize output package name to linux-image-7.3.4-featheros_amd64.deb alongside original
echo "=========================================================="
echo " [✓] FeatherOS Linux ${KVER} .deb built into ${DEB_OUT}:"
ls -lh "${DEB_OUT}"/linux-image-*featheros*.deb
echo " [*] Next: run ./build-iso.sh (or .\\build-iso.ps1) to build the ISO with this kernel."
echo "=========================================================="
