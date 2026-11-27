#!/usr/bin/env bash
# FeatherOS Persistent Data & AI Model Disk Builder (v0.4)
# Creates build/featheros-data.img (1 GB ext4) with:
#   - SLM: SmolLM2-135M-Instruct-Q4_K_M.gguf (~105 MB)
#   - VLM: SmolVLM-256M-Instruct-Q8_0.gguf (~175 MB) + mmproj (~190 MB)
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
DISK_IMG="${BUILD_DIR}/featheros-data.img"
STAGE_DIR="/tmp/featheros_data_stage"

SLM_CACHE="/tmp/SmolLM2-135M-Instruct-Q4_K_M.gguf"
SLM_URL="https://huggingface.co/bartowski/SmolLM2-135M-Instruct-GGUF/resolve/main/SmolLM2-135M-Instruct-Q4_K_M.gguf"

VLM_CACHE="/tmp/SmolVLM-256M-Instruct-Q8_0.gguf"
VLM_URL="https://huggingface.co/ggml-org/SmolVLM-256M-Instruct-GGUF/resolve/main/SmolVLM-256M-Instruct-Q8_0.gguf"

MMPROJ_CACHE="/tmp/mmproj-SmolVLM-256M-Instruct-f16.gguf"
MMPROJ_URL="https://huggingface.co/ggml-org/SmolVLM-256M-Instruct-GGUF/resolve/main/mmproj-SmolVLM-256M-Instruct-f16.gguf"

echo "=========================================================="
echo "   Building FeatherOS v0.4 Persistent Data & AI Disk      "
echo "=========================================================="

mkdir -p "${BUILD_DIR}"

if ! command -v mkfs.ext4 >/dev/null 2>&1; then
    echo " [*] Installing e2fsprogs..."
    apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y e2fsprogs
fi

download_if_missing() {
    local url="$1"
    local dst="$2"
    local label="$3"
    if [ ! -f "${dst}" ] || [ ! -s "${dst}" ]; then
        echo " [*] Downloading ${label}..."
        curl -fL --progress-bar "${url}" -o "${dst}"
    else
        echo " [*] Using cached ${label}"
    fi
}

download_if_missing "${SLM_URL}" "${SLM_CACHE}" "SmolLM2-135M-Instruct-Q4_K_M.gguf (~105 MB)"
download_if_missing "${VLM_URL}" "${VLM_CACHE}" "SmolVLM-256M-Instruct-Q8_0.gguf (~175 MB)"
download_if_missing "${MMPROJ_URL}" "${MMPROJ_CACHE}" "mmproj-SmolVLM-256M-Instruct-f16.gguf (~190 MB)"

rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/models/vlm" "${STAGE_DIR}/home"
cp "${SLM_CACHE}" "${STAGE_DIR}/models/SmolLM2-135M-Instruct-Q4_K_M.gguf"
cp "${VLM_CACHE}" "${STAGE_DIR}/models/vlm/SmolVLM-256M-Instruct-Q8_0.gguf"
cp "${MMPROJ_CACHE}" "${STAGE_DIR}/models/vlm/mmproj-SmolVLM-256M-Instruct-f16.gguf"

cat << 'EOF' > "${STAGE_DIR}/home/WELCOME.txt"
Welcome to FeatherOS v0.4!
--------------------------
Persistent directory: /root/persistent -> /mnt/feather/home

Mounted Local Neural Models (/usr/share/feather/models):
  - SLM: SmolLM2-135M-Instruct-Q4_K_M.gguf (llama-cli)
  - VLM: SmolVLM-256M-Instruct-Q8_0.gguf + mmproj (llama-mtmd-cli)

Try in Terminal:
  feather-ai status
  feather-ai ask "Explain Linux zRAM in one sentence"
  feather-ai run "show free disk space"
  feather-ai diagnose
  feather-ai inspect "Describe what is on this screen"
  feather-tui
  feather-install /dev/vdb   (install FeatherOS to virtual hard drive)
EOF

echo " [*] Creating 1024 MB ext4 image at ${DISK_IMG}..."
rm -f "${DISK_IMG}"
truncate -s 1024M "${DISK_IMG}"
mkfs.ext4 -F -L FEATHER_DATA -d "${STAGE_DIR}" "${DISK_IMG}" >/dev/null
rm -rf "${STAGE_DIR}"

SIZE_MB=$(du -m "${DISK_IMG}" | cut -f1)
echo "=========================================================="
echo " [✓] Persistent Data & SLM+VLM Model Disk created!"
echo " [✓] Output: ${DISK_IMG} (${SIZE_MB} MB)"
echo "=========================================================="
