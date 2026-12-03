# Portable OS/toolchain detection and base flags (GNU Make 4+ & BSD bmake & OpenBSD make)
_BSD := ${.CURDIR:C/.+/1/}

_P_MPATH-  = $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))
_P_MPATH-1 = ${MPATH}
_P_MPATH  := ${_P_MPATH-${_BSD}}

V ?= 0
_Q-0                 := @
_Q-${V}              ?=
Q                    ?= ${_Q-${V}}
_ECHO_V-0            := @echo
_ECHO_V-${V}         ?= @:
ECHO_V               ?= ${_ECHO_V-${V}}
_SUB_MAKE_FLAGS-0    := -s
_SUB_MAKE_FLAGS-${V} ?=
SUB_MAKE_FLAGS       ?= ${_SUB_MAKE_FLAGS-${V}}

_PWD-    = ${CURDIR}
_PWD-1   = ${.CURDIR}
pwd     := ${_PWD-${_BSD}}

_BNAME-  = $(notdir ${CURDIR})
_BNAME-1 = ${.CURDIR:T}
bname   := ${_BNAME-${_BSD}}

uname  != test "${cross}" = "" && uname || echo ${cross}
arch   != test "${CROSS_ARCH}" = "" && uname -m || echo ${CROSS_ARCH}
distro != test "${cross}" = "" && sed -n 's/^ID=//p' /etc/os-release 2>/dev/null | tr -d '"' || true

prefix-Darwin-arm64  := /opt/homebrew
prefix-Darwin-x86_64 := /usr/local
prefix-Darwin        := ${prefix-Darwin-${arch}}
prefix-Linux         := /usr
prefix-OpenBSD       := /usr/local
prefix-FreeBSD       := /usr/local
prefix-NetBSD        := /usr/pkg
prefix-DragonFly     := /usr/local
prefix-Msys          := /mingw64
prefix-MingW         := /ucrt64
prefix-MinGW64       := /mingw64
prefix-Android       :=
prefix-iOS           :=
prefix-${uname}      ?= /usr/local

PREFIX ?= ${prefix-${uname}}
add-prefix ?=
add-prefix-${uname} ?=
mod-prefix-${uname} ?=
add-prefix-glob ?=
NEED_WASI_CC ?=

_PORTABLE_DIALECT-1 := ${_P_MPATH:%=%/}portable-bsd.mk
_PORTABLE_DIALECT-  := ${_P_MPATH:%=%/}portable-gnu.mk
include ${_PORTABLE_DIALECT-${_BSD}}

prefix := ${pwd} ${add-prefix} ${add-prefix-dirs} ${PREFIX} ${prefix-${uname}} ${add-prefix-${uname}} ${mod-prefix-${uname}:%=${prefix-${uname}}/%}

PKG_CONFIG ?= env PKG_CONFIG_PATH="${PKG_CONFIG_PATH_EXTRA}" pkg-config

SYS-Msys     := Windows
SYS-MingW    := Windows
SYS-MinGW64  := Windows
SYS-${uname} ?= Unix
SYS          := ${SYS-${uname}}

cc-Msys     := /usr/bin/x86_64-w64-mingw32-gcc
cc-MingW    := /ucrt64/bin/gcc
cc-MinGW64  := /mingw64/bin/gcc
cc-${uname} ?= ${CC}
cc          := ${cc-${uname}}

cxx-Msys     := /usr/bin/x86_64-w64-mingw32-g++
cxx-MingW    := /ucrt64/bin/g++
cxx-MinGW64  := /mingw64/bin/g++
cxx-${uname} ?= ${CXX}
cxx          := ${cxx-${uname}}

AR ?= ar

SO-Windows := dll
SO-Unix    := so
SO         := ${SO-${SYS}}

EXE-Windows := .exe
EXE-Unix    :=
EXE         := ${EXE-${SYS}}

SANITIZE ?= 0
CFLAGS-SANITIZE-1  := -fsanitize=address -fsanitize=undefined -fno-omit-frame-pointer
LDFLAGS-SANITIZE-1 := -fsanitize=address -fsanitize=undefined

CFLAGS += ${prefix:%=-I%/include} ${CFLAGS-${SYS}} \
	${CFLAGS-${uname}} ${CFLAGS-${distro}} ${CFLAGS-${arch}} \
	${CFLAGS-SANITIZE-${SANITIZE}}
CFLAGS-BIN-Windows += -static
CFLAGS-m-Darwin += -ObjC

LDFLAGS += ${prefix:%=-L%/lib} ${LDFLAGS-${SYS}} \
	${LDFLAGS-${uname}} ${LDFLAGS-${distro}} \
	${LDFLAGS-SANITIZE-${SANITIZE}}

LDLIBS_DL-Linux     := -ldl
LDLIBS_DL-Darwin    := -ldl
LDLIBS_DL-${uname}  ?=
LDLIBS_DL           := ${LDLIBS_DL-${uname}}

LDLIBS_PTHREAD-Unix    := -lpthread
LDLIBS_PTHREAD-Windows :=
LDLIBS_PTHREAD         := ${LDLIBS_PTHREAD-${SYS}}

USE_LIBBSD ?= 0
_LIBBSD-1  := -lbsd
LDLIBS-alpine ?= ${_LIBBSD-${USE_LIBBSD}}

LDLIBS-Darwin += -lobjc
LDLIBS += ${LDLIBS-${SYS}} \
	${LDLIBS-${uname}} ${LDLIBS-${distro}}

WASM_CC      ?= ${WASI_CC}
WASI_SYSROOT ?=
WASM_CFLAGS  ?= --target=wasm32-wasi -ffreestanding -flto -O3 -D__wasm__ -fvisibility=hidden -I./include -I../include
WASM_LDFLAGS ?= -mexec-model=reactor -Wl,--gc-sections -Wl,--no-entry -Wl,--allow-undefined
WASM_OPT     ?= wasm-opt
