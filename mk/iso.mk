# libstele/mk/iso.mk — Reusable Isomorphic C Build & Validation Module for tty.pt
#
# Provides:
#   1. Header search path to <ttypt/iso.h> and <ttypt/stele*.h>
#   2. Normalized CFLAGS / LDFLAGS for native .so and browser .wasm targets
#   3. Built-in WASM binary ABI verification target (check-wasm)

_BSD := ${.CURDIR:C/.+/1/}
_MK_ISO_DIR-  = $(dir $(lastword $(MAKEFILE_LIST)))
_MK_ISO_DIR-1 =
_MK_ISO_DIR_INIT := ${_MK_ISO_DIR-${_BSD}}
MK_ISO_DIR ?= ${_MK_ISO_DIR_INIT}
MK_ISO_DIR != if [ -n "${MK_ISO_DIR}" ]; then echo "${MK_ISO_DIR}"; elif [ -n "${MPATH}" ]; then echo "${MPATH}/"; elif [ -d "external/libstele/mk" ]; then echo "external/libstele/mk/"; elif [ -d "../libstele/mk" ]; then echo "../libstele/mk/"; else echo "./"; fi
MK_ISO_INC != if [ -d "${MK_ISO_DIR}include/ttypt" ]; then echo "-I${MK_ISO_DIR}include"; elif [ -d "${MK_ISO_DIR}../include/ttypt" ]; then echo "-I${MK_ISO_DIR}../include"; elif [ -d "../libstele/include/ttypt" ]; then echo "-I../libstele/include"; else true; fi

# Toolchains
CC      ?= clang
WASI_CC ?= clang

# Native Shared Library Flags
ISO_SO_CFLAGS   += -fPIC -fvisibility=hidden ${MK_ISO_INC}
ISO_SO_LDFLAGS  += -shared

# WebAssembly Reactor Flags
ISO_WASM_CFLAGS  += --target=wasm32-wasi -fvisibility=hidden -D__wasm__ ${MK_ISO_INC}
ISO_WASM_LDFLAGS += -mexec-model=reactor \
                    -Wl,--gc-sections \
                    -Wl,--no-entry \
                    -Wl,--export=malloc \
                    -Wl,--export=free \
                    -Wl,--export=_initialize \
                    -Wl,--allow-undefined

ISO_WASM_AUDIT = ${MK_ISO_DIR}scripts/wasm-audit.sh
ISO_WASM_ALLOWED_EXPORTS = ${MK_ISO_DIR}scripts/wasm-allowed-exports.lst
ISO_WASM_AUDIT_FLAGS ?=

.PHONY: check-wasm
check-wasm:
	@if [ -n "${WASM_TARGETS}" ]; then \
		sh ${ISO_WASM_AUDIT} ${ISO_WASM_AUDIT_FLAGS} ${WASM_TARGETS}; \
	fi
