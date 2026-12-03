# GNU Make variable helpers (included only when _BSD is empty)
LIB := $(filter lib%,${all})
BIN := $(filter-out lib% %.wasm,${all})
ONELIB := $(patsubst lib%,%,$(firstword ${LIB}))

_LIB_OBJS = $(foreach _l,${LIB},${${_l}-obj-y} ${${_l}-obj-y-${SYS}} ${${_l}-obj-y-${uname}})
_BIN_OBJS = $(foreach _b,${BIN},${${_b}-obj-y} ${${_b}-obj-y-${SYS}} ${${_b}-obj-y-${uname}})

LIB-obj-default := $(foreach _l,${LIB},$(if $(wildcard src/${_l}.c src/${_l}.m src/${_l}.cpp),src/${_l}.o))
BIN-obj-default := $(foreach _b,${BIN},$(if $(wildcard src/${_b}.c src/${_b}.m src/${_b}.cpp),src/${_b}.o))

npm_inc := $(if $(filter-out libstele,${bname}),$(if $(filter-out stele,${ONELIB}),$(patsubst %,-I%,$(wildcard npm/node_modules/@tty-pt/*/include npm/node_modules/@ttypt/*/include node_modules/@tty-pt/*/include node_modules/@ttypt/*/include ../node_modules/@tty-pt/*/include ../node_modules/@ttypt/*/include ../../node_modules/@tty-pt/*/include ../../node_modules/@ttypt/*/include))))

MK_WASM_INC := $(if $(wildcard ${MPATH}/include/ttypt),-I${MPATH}/include,$(if $(wildcard ${MPATH}/../include/ttypt),-I${MPATH}/../include,$(if $(wildcard ../libstele/include/ttypt),-I../libstele/include)))

ifneq ($(strip ${WASM_SRCS}),)
_WASM_DEF := ${ONELIB}.wasm
WASM_ALLOC_SHIM := $(if $(filter-out libstele,${bname}),$(if $(filter-out stele,${ONELIB}),$(wildcard ${MPATH}/wasm_alloc_shim.c)))
WASM_MACRO_EXPORTS := $(shell for f in ${WASM_SRCS}; do [ -f "$$f" ] && awk -F'[(),]' '/ISO_EXPORT_AS/ {gsub(/[[:space:]]/, "", $$4); if ($$4 != "") print $$4; next} /(ISO_EXPORT|WASM_EXPORT)/ {gsub(/[[:space:]]/, "", $$3); if ($$3 != "") print $$3}' "$$f" 2>/dev/null; done | sort -u)
else
_WASM_DEF :=
WASM_ALLOC_SHIM :=
WASM_MACRO_EXPORTS :=
endif

WASM_LIB_NAME ?= lib${ONELIB}-wasm.a
ifneq ($(strip ${WASM_LIB_SRCS}),)
_WASM_AR := $(shell command -v llvm-ar-18 2>/dev/null || command -v llvm-ar 2>/dev/null || echo "${AR}")
WASM_LIB_INC_DIRS := $(shell for d in ${add-prefix} ${add-prefix-dirs} ${PREFIX}; do [ -n "$$d" ] && [ "$$d" != "/usr" ] && [ "$$d" != "/usr/local" ] && [ -d "$$d/include" ] && echo "-I$$d/include"; done || true)
_WASM_LIB_TGT := lib/${WASM_LIB_NAME}
else
_WASM_AR := ${AR}
WASM_LIB_INC_DIRS :=
_WASM_LIB_TGT :=
endif

_WASM_AUTO_TGT := $(if ${_WASM_LIB_TGT},wasm-lib)
_INSTALL_SVC_TGT := $(if ${SERVICE_NAME},install-services)
HEADERS := $(shell [ -d include ] && (cd include && find . -type f \( -name '*.h' -o -name '*.def' \) | sed 's|^\./||') 2>/dev/null || true)

ifneq ($(wildcard Doxyfile),)
MAN3 := $(wildcard man/*.3)
MAN1 := $(wildcard man/*.1)
else
MAN3 :=
MAN1 :=
endif
