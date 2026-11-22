#!/usr/bin/env bash
# FeatherOS Persistent Data & AI Model Disk Builder (v0.2)
# Creates build/featheros-data.img (512 MB ext4) with SmolLM2-135M-Instruct Q4_K_M GGUF
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
DISK_IMG="${BUILD_DIR}/featheros-data.img"
MODEL_CACHE="/tmp/SmolLM2-135M-Instruct-Q4_K_M.gguf"
MODEL_URL="https://huggingface.co/bartowski/SmolLM2-135M-Instruct-GGUF/resolve/main/SmolLM2-135M-Instruct-Q4_K_M.gguf"
STAGE_DIR="/tmp/featheros_data_stage"

echo "=========================================================="
echo "   Building FeatherOS Persistent Data & AI Model Disk     "
echo "=========================================================="

mkdir -p "${BUILD_DIR}"

if ! command -v mkfs.ext4 >/dev/null 2>&1; then
    echo " [*] Installing e2fsprogs..."
    apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y e2fsprogs
fi

# 1. Download SmolLM2-135M-Instruct Q4_K_M (~105 MB)
if [ ! -f "${MODEL_CACHE}" ] || [ ! -s "${MODEL_CACHE}" ]; then
    echo " [*] Downloading SmolLM2-135M-Instruct-Q4_K_M.gguf (~105 MB)..."
    curl -fL --progress-bar "${MODEL_URL}" -o "${MODEL_CACHE}"
else
    echo " [*] Using cached model at ${MODEL_CACHE}"
fi

# 2. Populate staging directory
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/models" "${STAGE_DIR}/home"
cp "${MODEL_CACHE}" "${STAGE_DIR}/models/SmolLM2-135M-Instruct-Q4_K_M.gguf"

cat << 'EOF' > "${STAGE_DIR}/home/WELCOME.txt"
Welcome to FeatherOS v0.2!
--------------------------
This directory (/root/persistent -> /mnt/feather/home) is backed by a
persistent ext4 VirtIO disk (build/featheros-data.img). Files saved here
survive reboots!

AI Models mounted in /usr/share/feather/models:
  - SmolLM2-135M-Instruct-Q4_K_M.gguf

Try in terminal:
  feather-ai status
  feather-ai ask "Explain what Linux zRAM is in one sentence"
  feather-ai run "show free disk space"
  feather-ai diagnose
  feather-ai inspect
  feather-tui
EOF

# 3. Create 512 MB ext4 image populated directly from staging directory (no loop mount needed!)
echo " [*] Creating 512 MB ext4 image at ${DISK_IMG}..."
rm -f "${DISK_IMG}"
truncate -s 512M "${DISK_IMG}"
mkfs.ext4 -F -L FEATHER_DATA -d "${STAGE_DIR}" "${DISK_IMG}" >/dev/null
rm -rf "${STAGE_DIR}"

SIZE_MB=$(du -m "${DISK_IMG}" | cut -f1)
echo "=========================================================="
echo " [✓] Persistent Data & AI Model Disk created!"
echo " [✓] Output: ${DISK_IMG} (${SIZE_MB} MB)"
echo "=========================================================="
