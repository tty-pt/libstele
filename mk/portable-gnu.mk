# GNU Make dialect helpers for portable.mk (zero-fork glob/pkgconfig + lazy WASI_CC)
ifneq ($(strip ${add-prefix-glob}),)
add-prefix-dirs := $(foreach _p,$(wildcard ${add-prefix-glob}),$(if $(wildcard ${_p}/.),${_p}))
else
add-prefix-dirs :=
endif

_PC_DIRS := $(foreach _d,${add-prefix} ${add-prefix-dirs} ${PREFIX},$(if $(wildcard ${_d}/lib/pkgconfig/.),${_d}/lib/pkgconfig))
_EMPTY :=
_SPACE := ${_EMPTY} ${_EMPTY}
_PC_JOINED := $(subst ${_SPACE},:,$(strip ${_PC_DIRS}))
ifneq (${_PC_JOINED},)
ifneq (${PKG_CONFIG_PATH},)
PKG_CONFIG_PATH_EXTRA := ${_PC_JOINED}:${PKG_CONFIG_PATH}
else
PKG_CONFIG_PATH_EXTRA := ${_PC_JOINED}
endif
else
PKG_CONFIG_PATH_EXTRA := ${PKG_CONFIG_PATH}
endif

ifeq ($(origin WASI_CC),undefined)
ifneq ($(strip ${NEED_WASI_CC}${WASM_SRCS}${WASM_LIB_SRCS}),)
WASI_CC := $(shell command -v clang-18 2>/dev/null || echo clang)
else
WASI_CC := clang
endif
endif
