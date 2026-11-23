# FeatherOS Top-Level Orchestrator Makefile (v0.4)

BUILD_DIR   := build
SCRIPTS_DIR := scripts

.PHONY: all help kernel-defconfig kernel-menuconfig kernel rootfs desktop data-disk iso clean

all: help

help:
	@echo "=========================================================="
	@echo "                 FeatherOS v0.4 Build System              "
	@echo "=========================================================="
	@echo "Available targets:"
	@echo "  make kernel-defconfig   - Apply baseline FeatherOS kernel config"
	@echo "  make kernel-menuconfig  - Open interactive kernel menuconfig"
	@echo "  make kernel             - Compile Linux 7.3.4 kernel (build/bzImage)"
	@echo "  make rootfs             - Build minimal BusyBox initramfs"
	@echo "  make data-disk          - Build 1 GB ext4 VirtIO disk (SmolLM2 + SmolVLM)"
	@echo "  make desktop            - Build Wayland + AI desktop initramfs"
	@echo "  make iso                - Build bootable hybrid ISO (build/featheros.iso)"
	@echo "  make clean              - Clean build artifacts"
	@echo "=========================================================="

kernel-defconfig:
	@bash $(SCRIPTS_DIR)/build_kernel.sh defconfig

kernel-menuconfig:
	@bash $(SCRIPTS_DIR)/build_kernel.sh menuconfig

kernel:
	@bash $(SCRIPTS_DIR)/build_kernel.sh build

rootfs:
	@bash $(SCRIPTS_DIR)/build_rootfs.sh

data-disk:
	@bash $(SCRIPTS_DIR)/build_data_disk.sh

desktop:
	@bash $(SCRIPTS_DIR)/build_desktop_rootfs.sh

iso:
	@bash $(SCRIPTS_DIR)/build_iso.sh

clean:
	@rm -rf $(BUILD_DIR)/*
	@touch $(BUILD_DIR)/.gitkeep
	@echo "Build directory cleaned."
