# Build and test the SymC++ Swift binding.
#
# Usage (from anywhere):
#   make -C bindings/swift SYMCPP_LIB_DIR=/abs/path/to/build test example
#
# Requirements: Swift 5.9+ toolchain (swift/swiftc) and the native
# libsymcpp_c shared library.

SWIFT_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
ROOT_DIR := $(abspath $(SWIFT_DIR)/../..)
SYMCPP_LIB_DIR ?= $(ROOT_DIR)/build
BUILD := $(SWIFT_DIR)/.build
SWIFT ?= swift
SWIFT_BUILD_FLAGS := --package-path "$(SWIFT_DIR)" -c release --build-path "$(BUILD)" \
	-Xlinker -L"$(abspath $(SYMCPP_LIB_DIR))" \
	-Xlinker -rpath -Xlinker "$(abspath $(SYMCPP_LIB_DIR))"

.PHONY: all build test example clean

all: build

build:
	$(SWIFT) build $(SWIFT_BUILD_FLAGS)

test: build
	LD_LIBRARY_PATH="$(abspath $(SYMCPP_LIB_DIR))$${LD_LIBRARY_PATH:+:$$LD_LIBRARY_PATH}" \
		"$(BUILD)/release/SymCppTests"

example: build
	LD_LIBRARY_PATH="$(abspath $(SYMCPP_LIB_DIR))$${LD_LIBRARY_PATH:+:$$LD_LIBRARY_PATH}" \
		"$(BUILD)/release/Basic"

clean:
	rm -rf "$(BUILD)"
