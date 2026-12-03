# FeatherOS Reproducible ISO Builder Container
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    bash ca-certificates curl wget git squashfs-tools xorriso mtools \
    grub-pc-bin grub-efi-amd64-bin grub-common e2fsprogs dosfstools \
    qemu-system-x86 ovmf cpio gzip xz-utils python3 && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
CMD ["/bin/bash", "-lc", "bash scripts/build_desktop_rootfs.sh && bash scripts/build_iso.sh && (cd build && sha256sum featheros.iso featheros-root.squashfs boot_initramfs.cpio.gz > SHA256SUMS)"]
