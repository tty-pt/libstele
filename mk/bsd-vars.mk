# OpenBSD/FreeBSD/NetBSD make variable helpers (included only when _BSD=1)
LIB := ${all:Mlib*}
BIN := ${all:Nlib*:N*.wasm}

ONELIB :=
.for _l in ${LIB}
.  if empty(ONELIB)
ONELIB := ${_l:S/^lib//}
.  endif
.endfor

_LIB_OBJS :=
LIB-obj-default :=
.for _l in ${LIB}
_LIB_OBJS += ${${_l}-obj-y} ${${_l}-obj-y-${SYS}} ${${_l}-obj-y-${uname}}
.  if exists(src/${_l}.c) || exists(src/${_l}.m) || exists(src/${_l}.cpp)
LIB-obj-default += src/${_l}.o
.  endif
.endfor

_BIN_OBJS :=
BIN-obj-default :=
.for _b in ${BIN}
_BIN_OBJS += ${${_b}-obj-y} ${${_b}-obj-y-${SYS}} ${${_b}-obj-y-${uname}}
.  if exists(src/${_b}.c) || exists(src/${_b}.m) || exists(src/${_b}.cpp)
BIN-obj-default += src/${_b}.o
.  endif
.endfor

.if "${bname}" != "libstele" && "${ONELIB}" != "stele"
npm_inc != for d in npm/node_modules/@tty-pt/*/include npm/node_modules/@ttypt/*/include node_modules/@tty-pt/*/include node_modules/@ttypt/*/include ../node_modules/@tty-pt/*/include ../node_modules/@ttypt/*/include ../../node_modules/@tty-pt/*/include ../../node_modules/@ttypt/*/include; do [ -d "$$d" ] && echo "-I$$d"; done || true
.else
npm_inc :=
.endif

.if exists(${MPATH}/include/ttypt)
MK_WASM_INC := -I${MPATH}/include
.elif exists(${MPATH}/../include/ttypt)
MK_WASM_INC := -I${MPATH}/../include
.elif exists(../libstele/include/ttypt)
MK_WASM_INC := -I../libstele/include
.else
MK_WASM_INC :=
.endif

.if !empty(WASM_SRCS)
_WASM_DEF := ${ONELIB}.wasm
.  if "${bname}" != "libstele" && "${ONELIB}" != "stele" && exists(${MPATH}/wasm_alloc_shim.c)
WASM_ALLOC_SHIM := ${MPATH}/wasm_alloc_shim.c
.  else
WASM_ALLOC_SHIM :=
.  endif
WASM_MACRO_EXPORTS != for f in ${WASM_SRCS}; do [ -f "$$f" ] && awk -F'[(),]' '/ISO_EXPORT_AS/ {gsub(/[[:space:]]/, "", $$4); if ($$4 != "") print $$4; next} /(ISO_EXPORT|WASM_EXPORT)/ {gsub(/[[:space:]]/, "", $$3); if ($$3 != "") print $$3}' "$$f" 2>/dev/null; done | sort -u
.else
_WASM_DEF :=
WASM_ALLOC_SHIM :=
WASM_MACRO_EXPORTS :=
.endif

WASM_LIB_NAME ?= lib${ONELIB}-wasm.a
.if !empty(WASM_LIB_SRCS)
_WASM_AR != command -v llvm-ar-18 2>/dev/null || command -v llvm-ar 2>/dev/null || echo "${AR}"
WASM_LIB_INC_DIRS != for d in ${add-prefix} ${add-prefix-dirs} ${PREFIX}; do [ -n "$$d" ] && [ "$$d" != "/usr" ] && [ "$$d" != "/usr/local" ] && [ -d "$$d/include" ] && echo "-I$$d/include"; done || true
_WASM_LIB_TGT := lib/${WASM_LIB_NAME}
_WASM_AUTO_TGT := wasm-lib
.else
_WASM_AR := ${AR}
WASM_LIB_INC_DIRS :=
_WASM_LIB_TGT :=
_WASM_AUTO_TGT :=
.endif

.if !empty(SERVICE_NAME)
_INSTALL_SVC_TGT := install-services
.else
_INSTALL_SVC_TGT :=
.endif

HEADERS != [ -d include ] && (cd include && find . -type f \( -name '*.h' -o -name '*.def' \) | sed 's|^\./||') 2>/dev/null || true

.if exists(Doxyfile)
MAN3 != ls man/*.3 2>/dev/null || true
MAN1 != ls man/*.1 2>/dev/null || true
.else
MAN3 :=
MAN1 :=
.endif
