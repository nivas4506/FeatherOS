#!/usr/bin/env bash
# Build FeatherOS bootable ISO inside a reproducible Docker container
set -e
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

docker build -t featheros-builder "${ROOT_DIR}"
docker run --rm --privileged \
    -v "${ROOT_DIR}:/workspace" \
    featheros-builder
