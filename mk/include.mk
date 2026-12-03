_BSD := ${.CURDIR:C/.+/1/}

_MPATH-  = $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))
_MPATH-1 =
_MPATH_INIT := ${_MPATH-${_BSD}}
MPATH ?= ${_MPATH_INIT}
MPATH != if [ -n "${MPATH}" ] && [ -f "${MPATH}/portable.mk" ]; then echo "${MPATH}"; elif [ -n "${MK_INC}" ]; then dirname "${MK_INC}"; elif [ -f "mk/portable.mk" ]; then echo "mk"; elif [ -f "../libstele/mk/portable.mk" ]; then echo "../libstele/mk"; elif [ -f "../../external/libstele/mk/portable.mk" ]; then echo "../../external/libstele/mk"; elif [ -f "${HOME}/.local/share/ttypt/mk/portable.mk" ]; then echo "${HOME}/.local/share/ttypt/mk"; elif [ -f "/usr/local/share/ttypt/mk/portable.mk" ]; then echo "/usr/local/share/ttypt/mk"; else echo "/usr/share/ttypt/mk"; fi

all:

_GLFW_MK-1 := ${MPATH}/glfw.mk
_GLFW_MK-  := /dev/null
include ${_GLFW_MK-${MK_USE_GLFW}}
include ${MPATH}/portable.mk
include ${MPATH}/cx.mk

WARN := -Wall -Wextra -Wpedantic

share-dir ?= ${bname}
all ?= ${bname}

_VARS_MK-1 := ${MPATH}/bsd-vars.mk
_VARS_MK-  := ${MPATH}/gnu-vars.mk
include ${_VARS_MK-${_BSD}}

INSTALL_BIN ?= ${BIN}

CFLAGS := ${WARN} ${CFLAGS} ${npm_inc}

# Centralized WebAssembly Toolchain & Optimization Rules
WASM_CFLAGS += ${MK_WASM_INC} ${npm_inc}
WASM_LDFLAGS ?=

# Downstream reactor modules set their own non-overlapping WASM_GLOBAL_BASE
# in [65536 .. 2097152); the stele substrate host sits at 2097152 (2 MB).
WASM_GLOBAL_BASE ?= 65536

_WASM_CORE_BASE    := -mexec-model=reactor -Wl,--gc-sections -Wl,--no-entry -Wl,--allow-undefined -Wl,--global-base=${WASM_GLOBAL_BASE}
_WASM_LD-stele     := ${_WASM_CORE_BASE} -Wl,--initial-memory=16777216 -Wl,--export=malloc -Wl,--export=free -Wl,--export=calloc -Wl,--export=realloc
_WASM_LD-${ONELIB} ?= ${_WASM_CORE_BASE} -Wl,--import-memory -Wl,-z,stack-size=32768 -Wl,--wrap=malloc -Wl,--wrap=free -Wl,--wrap=calloc -Wl,--wrap=realloc
WASM_CORE_LDFLAGS  := ${_WASM_LD-${ONELIB}}

WASM_PATH ?= npm/dist
WASM      ?= ${_WASM_DEF}

ALL_WASM_EXPORTS = ${WASM_EXPORTS} ${WASM_MACRO_EXPORTS}
WASM_EXPORT_FLAGS := ${ALL_WASM_EXPORTS:%=-Wl,--export=%}
wasmtarget := ${WASM:%=${WASM_PATH}/%}

FOLDER ?= ttypt

.SUFFIXES: .${SO} .m .c .o .cpp

all := ${LIB:%=lib/%.${SO}} ${BIN:%=bin/%${EXE}}

all: ${all}

LIB-obj-y  ?= ${LIB-obj-default} ${_LIB_OBJS}
BIN-obj-y  ?= ${BIN-obj-default} ${_BIN_OBJS}

CFLAGS-LIB = -fPIC ${EXTRA_CFLAGS}

info:
	@echo MPATH ${MPATH}
	@echo BIN ${BIN}
	@echo LIB ${LIB}
	@echo LIB-obj-y ${LIB-obj-y}
	@echo BIN-obj-y ${BIN-obj-y}
	@echo HEADERS ${HEADERS}

bintarget := ${BIN:%=bin/%${EXE}}
$(bintarget): ${LIB:%=lib/%.${SO}} ${BIN-obj-y}
	@mkdir -p ${@D}/.tmp
	def=""; if [ -f "${@:bin/%${EXE}=src/%.c}" ] || [ -f "${@:bin/%${EXE}=src/%.m}" ] || [ -f "${@:bin/%${EXE}=src/%.cpp}" ]; then def="${@:bin/%${EXE}=src/%.o}"; fi; \
	${cc} -o ${@D}/.tmp/${@F} $$def ${${@:bin/%${EXE}=%}-obj-y} ${${@:bin/%${EXE}=%}-obj-y-${SYS}} ${${@:bin/%${EXE}=%}-obj-y-${uname}} ${LDFLAGS} ${LDFLAGS-${@:bin/%${EXE}=%}} ${LDFLAGS-${@:bin/%${EXE}=%}-${SYS}} ${LDFLAGS-${@:bin/%${EXE}=%}-${uname}} ${LDLIBS-${@:bin/%${EXE}=%}-${SYS}} ${LDLIBS-${@:bin/%${EXE}=%}} ${LDLIBS-${@:bin/%${EXE}=%}-${uname}} ${LDLIBS} && mv -f ${@D}/.tmp/${@F} $@

LDFLAGS-SHARED-Darwin = -Wl,-install_name,$@
LDFLAGS-SHARED-Linux ?= -Wl,-soname,${@F} ${add-prefix:%=-Wl,-rpath,%/lib}
libtarget := ${LIB:%=lib/%.${SO}}
$(libtarget): ${LIB-obj-y}
	@mkdir -p ${@D}/.tmp
	def=""; if [ -f "${@:lib/%.${SO}=src/%.c}" ] || [ -f "${@:lib/%.${SO}=src/%.m}" ] || [ -f "${@:lib/%.${SO}=src/%.cpp}" ]; then def="${@:lib/%.${SO}=src/%.o}"; fi; \
	${cc} -o ${@D}/.tmp/${@F} $$def ${${@:lib/%.${SO}=%}-obj-y} ${${@:lib/%.${SO}=%}-obj-y-${SYS}} ${${@:lib/%.${SO}=%}-obj-y-${uname}} -shared ${LDFLAGS-SHARED-${uname}} ${LDFLAGS} ${LDFLAGS-${@:lib/%.${SO}=%}-${SYS}} ${LDFLAGS-${@:lib/%.${SO}=%}-${uname}} ${LDFLAGS-${@:lib/%.${SO}=%}} ${LDLIBS-${@:lib/%.${SO}=%}} ${LDLIBS-${@:lib/%.${SO}=%}-${SYS}} ${LDLIBS-${@:lib/%.${SO}=%}-${uname}} ${LDLIBS} && mv -f ${@D}/.tmp/${@F} $@
	@test -z "${SONAME-${@:lib/%.${SO}=%}}" || ln -sf ${@:lib/%=%} lib/${SONAME-${@:lib/%.${SO}=%}}.${SO}

.c.o:
	${cc} -MMD -MP -MT $@ -MF $@.d -c -o $@ ${CFLAGS} ${CFLAGS-${@:src/%.o=%-o}} $<

_ALL_OBJ = ${LIB-obj-y} ${BIN-obj-y}
_ALL_OBJ_D = ${_ALL_OBJ:.o=.o.d}
-include ${_ALL_OBJ_D} /dev/null

.m.o:
	${cc} -c -o $@ ${CFLAGS} ${CFLAGS-m-${uname}} ${CFLAGS-${@:src/%.o=%-o}} $<

.cpp.o:
	${cxx} -c -o $@ ${CFLAGS} ${CFLAGS-${@:src/%.o=%-o}} $<

dirs += bin lib
$(dirs):
	@mkdir $@ 2>/dev/null || true

CLEAN_EXTRA ?=

clean: clean-extra
	@rm -rf src/*.o src/*.o.d src/*.d src/*.cx.c src/*.cx.h ${LIB-obj-y} ${LIB-obj-y:%=%.d} ${BIN-obj-y} ${BIN-obj-y:%=%.d} \
		${LIB:%=lib/%.${SO}} ${LIB:%=lib/${SONAME-%}.${SO}} \
		${BIN:%=bin/%${EXE}} lib/.tmp bin/.tmp objects-set.mk ${CLEAN_EXTRA} 2>/dev/null || true

clean-extra::

install-share-dirs := ${share-dirs:%=share/${share-dir}/%}
install-share-dirs := ${install-share-dirs:%=${DESTDIR}${PREFIX}/%} ${DESTDIR}${PREFIX}/share/${share-dir}

install-dirs += lib bin include include/${FOLDER} lib/pkgconfig
install-dirs += share/man/man1 share/man/man3
install-dirs := ${install-dirs:%=${DESTDIR}${PREFIX}/%}
$(install-dirs) $(install-share-dirs):
	install -d $@

PC_FILES ?=
installed-pc := ${PC_FILES:%=${DESTDIR}${PREFIX}/lib/pkgconfig/%}
$(installed-pc): ${PC_FILES} ${DESTDIR}${PREFIX}/lib/pkgconfig
	@if [ -n "${PREFIX}" ]; then \
		sed "s|^prefix=.*|prefix=${PREFIX}|" ${@:${DESTDIR}${PREFIX}/lib/pkgconfig/%=%} > $@.tmp; \
	else \
		cp ${@:${DESTDIR}${PREFIX}/lib/pkgconfig/%=%} $@.tmp; \
	fi && install -m 644 $@.tmp $@ && rm -f $@.tmp

installed-headers := ${HEADERS:%=include/%}
installed-headers := ${installed-headers:%=${DESTDIR}${PREFIX}/%}
$(installed-headers): ${DESTDIR}${PREFIX}/include ${HEADERS:%=include/%}
	@mkdir -p ${@D}
	@(cmp -s ${@:${DESTDIR}${PREFIX}/%=%} $@ 2>/dev/null) || install -m 644 ${@:${DESTDIR}${PREFIX}/%=%} $@

installed-libs := ${LIB:%=lib/%.${SO}}
installed-libs := ${installed-libs:%=${DESTDIR}${PREFIX}/%}
$(installed-libs): ${DESTDIR}${PREFIX}/lib ${LIB:%=lib/%.${SO}}
	@(cmp -s ${@:${DESTDIR}${PREFIX}/%=%} $@ 2>/dev/null) || install -m 644 ${@:${DESTDIR}${PREFIX}/%=%} $@
	test -z "${SONAME-${@:${DESTDIR}${PREFIX}/lib/%.${SO}=%}}" || ln -sf ${@:${DESTDIR}${PREFIX}/lib/%=%} ${DESTDIR}${PREFIX}/lib/${SONAME-${@:${DESTDIR}${PREFIX}/lib/%.${SO}=%}}.${SO}

installed-share := ${share:%=${DESTDIR}${PREFIX}/share/${share-dir}/%}
$(installed-share): ${install-share-dirs} ${share}
	mkdir -p ${@D}
	install -m 644 ${@:${DESTDIR}${PREFIX}/share/${share-dir}/%=%} $@

share-flat ?=
install-share-flat: ${share-flat}
	@for f in ${share-flat} ""; do \
		[ -z "$$f" ] && continue; \
		install -d "${DESTDIR}${PREFIX}/share/${share-dir}" && \
		install -m 644 "$$f" "${DESTDIR}${PREFIX}/share/${share-dir}/$${f##*/}" || exit 1; \
	done

installed-lib-Windows := $(LIB:%=${DESTDIR}${PREFIX}/bin/%.${SO})
$(installed-lib-Windows): ${LIB:%=lib/%.${SO}} ${DESTDIR}${PREFIX}/bin
	install -m 644 ${@:${DESTDIR}${PREFIX}/bin/%=lib/%} $@

installed-dep-dlls-Windows := ${install-dep-dlls-Windows:%=${DESTDIR}${PREFIX}/bin/%}
$(installed-dep-dlls-Windows): ${DESTDIR}${PREFIX}/bin
	install -m 644 ${PREFIX}/bin/${@:${DESTDIR}${PREFIX}/bin/%=%} $@

FORBIDDEN_INSTALL_BINS ?= test [ sh cp mv rm ln ls cat echo true false chmod chown install sed awk grep

check-install-bin:
	@for b in ${INSTALL_BIN} ""; do \
		[ -z "$$b" ] && continue; \
		for f in ${FORBIDDEN_INSTALL_BINS}; do \
			if [ "$$b" = "$$f" ]; then \
				echo "ERROR: refusing to install binary named '$$b' into ${DESTDIR}${PREFIX}/bin (shadows POSIX utility)" >&2; \
				exit 1; \
			fi; \
		done; \
	done

installed-bin := $(INSTALL_BIN:%=$(DESTDIR)$(PREFIX)/bin/%${EXE})
$(installed-bin): check-install-bin ${INSTALL_BIN:%=bin/%${EXE}} ${DESTDIR}${PREFIX}/bin
	install -m 755 ${@:$(DESTDIR)$(PREFIX)/%=%} $@

install-info:
	@echo ${installed-bin}

docs: docs-bin
	@if [ -f Doxyfile ] && command -v doxygen >/dev/null 2>&1; then \
		if [ -f "${MPATH}/Doxyfile" ]; then \
			(cat "${MPATH}/Doxyfile"; echo; grep -vE '^[[:space:]]*@INCLUDE[[:space:]]*=.*mk/Doxyfile' Doxyfile) | doxygen - || true; \
		else \
			doxygen Doxyfile || true; \
		fi; \
	fi

docs-bin:
	@if [ -f Doxyfile ] && [ -f "${MPATH}/Doxyfile-bin" ] && command -v doxygen >/dev/null 2>&1; then \
		if [ -f "${MPATH}/Doxyfile" ]; then \
			(cat "${MPATH}/Doxyfile"; echo; grep -vE '^[[:space:]]*@INCLUDE[[:space:]]*=.*mk/Doxyfile' Doxyfile; echo; grep -vE '^[[:space:]]*@INCLUDE[[:space:]]*=[[:space:]]*Doxyfile' "${MPATH}/Doxyfile-bin") | doxygen - || true; \
		else \
			doxygen "${MPATH}/Doxyfile-bin" || true; \
		fi; \
	fi

installed-man3 := ${MAN3:man/%=${DESTDIR}${PREFIX}/share/man/man3/%}
$(installed-man3): ${MAN3} ${DESTDIR}${PREFIX}/share/man/man3
	install -m 644 ${@:${DESTDIR}${PREFIX}/share/man/man3/%=man/%} $@

installed-man1 := ${MAN1:man/%=${DESTDIR}${PREFIX}/share/man/man1/%}
$(installed-man1): ${MAN1} ${DESTDIR}${PREFIX}/share/man/man1
	install -m 644 ${@:${DESTDIR}${PREFIX}/share/man/man1/%=man/%} $@

compress-man:
	@find ${DESTDIR}${PREFIX}/share/man -type f -name '*.[0-9]' -exec gzip -f {} \; 2>/dev/null || true

installed-extra := ${install-extra:%=${DESTDIR}${PREFIX}/%}
$(installed-extra): ${install-extra}
	install -m 644 ${@:${DESTDIR}${PREFIX}/%=%} $@

# Linkable WASM32 static archive (lib<name>-wasm.a) for downstream WASM apps
WASM_LIB_CC  ?= ${WASI_CC}
WASM_AR      ?= ${_WASM_AR}
WASM_LIB_SRCS ?=
WASM_LIB_OBJ_DIR ?= build/wasm
WASM_LIB_CFLAGS ?= --target=wasm32-wasi -std=c11 -D_POSIX_C_SOURCE=200809L -O2 -DNDEBUG -fvisibility=hidden -D__wasm__ -I./include ${MK_WASM_INC} ${WASM_LIB_INC_DIRS}
WASM_LIB_EXTRA_CFLAGS ?=
WASM_LIB_AUTO ?= 1
wasm-lib-target := ${_WASM_LIB_TGT}
_WASM_AUTO-1 = ${_WASM_AUTO_TGT}
_WASM_AUTO-0 =

all: ${_WASM_AUTO-${WASM_LIB_AUTO}}
wasm-lib: ${wasm-lib-target}

${wasm-lib-target}: ${WASM_LIB_SRCS} ${HEADERS:%=include/%}
	@if [ -n "${WASM_LIB_SRCS}" ]; then \
		if ! command -v "${WASM_LIB_CC}" >/dev/null 2>&1 || ! { echo '#include <stdio.h>'; echo 'int x;'; } | "${WASM_LIB_CC}" --target=wasm32-wasi -c -x c - -o /dev/null 2>/dev/null; then \
			echo "Skipping $@ — WASI toolchain (${WASM_LIB_CC}) unavailable"; \
			exit 0; \
		fi; \
		mkdir -p lib "${WASM_LIB_OBJ_DIR}"; \
		objs=""; \
		for src in ${WASM_LIB_SRCS}; do \
			obj="${WASM_LIB_OBJ_DIR}/$$(echo "$$src" | sed 's|^\.\./||g; s|/|_|g; s|\.c$$|.o|')"; \
			objs="$$objs $$obj"; \
			need=0; \
			if [ ! -f "$$obj" ] || [ "$$src" -nt "$$obj" ]; then need=1; fi; \
			if [ "$$need" = 0 ]; then \
				for h in ${HEADERS:%=include/%}; do [ "$$h" -nt "$$obj" ] && { need=1; break; }; done; \
			fi; \
			if [ "$$need" = 1 ]; then \
				${WASM_LIB_CC} ${WASM_LIB_CFLAGS} ${WASM_LIB_EXTRA_CFLAGS} ${npm_inc} -c "$$src" -o "$$obj" || exit 1; \
			fi; \
		done; \
		rm -f $@ && ${WASM_AR} rcs $@ $$objs; \
	fi

install-wasm-lib:
	@if [ -n "${wasm-lib-target}" ] && [ -f "${wasm-lib-target}" ]; then \
		install -d "${DESTDIR}${PREFIX}/share/${share-dir}" && \
		install -m 644 "${wasm-lib-target}" "${DESTDIR}${PREFIX}/share/${share-dir}/${WASM_LIB_NAME}"; \
	fi

include ${MPATH}/service.mk

INSTALL_EXTRA_TARGETS += ${_INSTALL_SVC_TGT}
UNINSTALL_EXTRA_PATHS ?=

install: check-install-bin ${install-dirs} ${installed-headers} ${installed-libs} ${installed-pc} ${installed-share} install-share-flat install-wasm-lib ${installed-bin} ${installed-lib-${SYS}} ${installed-dep-dlls-${SYS}} ${installed-man3} ${installed-man1} ${installed-extra} ${INSTALL_EXTRA_TARGETS}
	@$(MAKE) compress-man

uninstall:
	rm -rf ${installed-headers} ${installed-libs} ${installed-pc} ${installed-share} ${installed-bin} ${installed-lib-${SYS}} ${installed-dep-dlls-${SYS}} ${install-share-dirs} ${installed-man3} ${installed-man1} ${UNINSTALL_EXTRA_PATHS}

wasm: ${wasmtarget} ${wasm-lib-target}

$(wasmtarget): ${WASM_SRCS} ${WASM_ALLOC_SHIM}
	@if [ -n "${WASM_SRCS}" ]; then \
		mkdir -p ${@D} && \
		${WASM_CC} ${WASM_CFLAGS} ${WASM_EXTRA_CFLAGS} ${WASM_CORE_LDFLAGS} ${WASM_LDFLAGS} ${WASM_EXPORT_FLAGS} -o $@ ${WASM_SRCS} ${WASM_ALLOC_SHIM} && \
		if [ -n "${WASM_OPT}" ] && command -v "${WASM_OPT}" >/dev/null 2>&1; then ${WASM_OPT} -O3 $@ -o $@ 2>/dev/null || true; fi; \
	fi

clean-wasm:
	@rm -f ${wasmtarget} ${wasm-lib-target}
	@if [ -n "${WASM_LIB_SRCS}" ]; then rm -rf "${WASM_LIB_OBJ_DIR}"; fi

statictarget := ${LIB:%=lib/%.a}
$(statictarget): ${LIB-obj-y}
	@mkdir -p ${@D}
	def=""; if [ -f "${@:lib/%.a=src/%.c}" ] || [ -f "${@:lib/%.a=src/%.m}" ] || [ -f "${@:lib/%.a=src/%.cpp}" ]; then def="${@:lib/%.a=src/%.o}"; fi; \
	rm -f $@ && ${AR} rcs $@ $$def ${${@:lib/%.a=%}-obj-y} ${${@:lib/%.a=%}-obj-y-${SYS}} ${${@:lib/%.a=%}-obj-y-${uname}}

static: ${statictarget}

installed-static := ${LIB:%=${DESTDIR}${PREFIX}/lib/%.a}
$(installed-static): ${DESTDIR}${PREFIX}/lib ${statictarget}
	install -m 644 ${@:${DESTDIR}${PREFIX}/%=%} $@
	@test -z "${SONAME-${@:${DESTDIR}${PREFIX}/lib/%.a=%}}" || ln -sf ${@:${DESTDIR}${PREFIX}/lib/%=%} ${DESTDIR}${PREFIX}/lib/${SONAME-${@:${DESTDIR}${PREFIX}/lib/%.a=%}}.a

install-static: static ${install-dirs} ${installed-headers} ${installed-static}

clean-static:
	@rm -f ${LIB:%=lib/%.a} ${LIB:%=lib/${SONAME-%}.a} 2>/dev/null || true

TEST_SRC_DIR   ?=
TEST_BIN_DIR   ?=
_TEST_BIN_PFX   = ${TEST_BIN_DIR:%=%/}
_TEST_SRC_PFX   = ${TEST_SRC_DIR:%=%/}
TEST_BINS_AUTO := ${TESTS:%=${_TEST_BIN_PFX}%${EXE}}
TEST_DEPS      ?= all
TEST_LDLIBS    ?= ${ONELIB:%=-l%} ${LDLIBS-lib${ONELIB}}
TEST_ENV       ?= LD_LIBRARY_PATH=./lib

_POST_MK-1 := ${MPATH}/bsd-post.mk
_POST_MK-  := ${MPATH}/gnu-post.mk
include ${_POST_MK-${_BSD}}

test-suite: ${TEST_BINS_AUTO}
	@set -e; for t in ${TEST_BINS_AUTO}; do \
		echo "Running $$t..."; \
		${TEST_ENV} ./$$t; \
	done

clean-test-suite:
	@rm -f ${TEST_BINS_AUTO}

clean: clean-wasm clean-static clean-test-suite

# Optional Node.js & WebAssembly bindings (zero boilerplate for leaf Makefiles)
NPM ?= npm
NPM_BUILD_DEPS ?=
NPM_BUILD_SCRIPT ?= build
NPM_TEST_ENV ?=

npm-build: ${NPM_BUILD_DEPS}
	@if [ -d npm ] && [ -n "${NPM_BUILD_SCRIPT}" ]; then \
		if command -v ${NPM} >/dev/null 2>&1; then \
			(cd npm && ${NPM} run ${NPM_BUILD_SCRIPT}); \
		else \
			echo "Skipping npm build — ${NPM} not found"; \
		fi; \
	fi

npm-test: npm-build
	@if [ -d npm ] && command -v ${NPM} >/dev/null 2>&1; then \
		(cd npm && ${NPM_TEST_ENV} ${NPM} test); \
	fi

.PHONY: all static install-static clean-static test-suite clean-test-suite docs docs-bin compress-man clean clean-extra install check-install-bin install-share-flat install-wasm-lib uninstall wasm wasm-lib clean-wasm npm-build npm-test
