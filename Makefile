# lvgl-shell — first-run Wayland / LVGL tablet shell for cloverplus Debian.
# Default target cross-compiles an aarch64 glibc binary.
# Requires the LVGL submodule: git submodule update --init --recursive
#
#   make            # aarch64 (for the tablet)
#   make native     # optional x86_64 build for a labwc session on this machine
#   make clean

CMAKE     ?= cmake
GENERATOR ?= Ninja
SRC_DIR   := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))

ifeq ($(wildcard $(SRC_DIR)/third_party/lvgl/CMakeLists.txt),)
$(error LVGL submodule is missing. Run: git submodule update --init --recursive)
endif
AARCH64_DIR := $(SRC_DIR)/obj-aarch64
NATIVE_DIR  := $(SRC_DIR)/obj-native

.PHONY: all aarch64 native clean configure-aarch64 configure-native

all: aarch64

configure-aarch64:
	$(CMAKE) -S $(SRC_DIR) -B $(AARCH64_DIR) -G "$(GENERATOR)" \
	  -DCMAKE_BUILD_TYPE=Release \
	  -DCMAKE_TOOLCHAIN_FILE=$(SRC_DIR)/cmake/aarch64-linux-gnu.cmake

aarch64: configure-aarch64
	$(CMAKE) --build $(AARCH64_DIR)
	@echo "aarch64 binary: $(SRC_DIR)/bin/lvgl-shell"

configure-native:
	$(CMAKE) -S $(SRC_DIR) -B $(NATIVE_DIR) -G "$(GENERATOR)" \
	  -DCMAKE_BUILD_TYPE=Release

native: configure-native
	$(CMAKE) --build $(NATIVE_DIR)
	@echo "native binary: $(SRC_DIR)/bin/lvgl-shell-$(shell uname -m)"

clean:
	rm -rf $(AARCH64_DIR) $(NATIVE_DIR)
	rm -f $(SRC_DIR)/bin/lvgl-shell $(SRC_DIR)/bin/lvgl-shell-*
