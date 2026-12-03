all := libstele stele_dlopen_test stele_port_test
libstele-obj-y := src/stele_event.o src/stele_wq.o src/stele_job.o src/stele_proc.o src/stele_ipc.o src/stele_json.o

LDLIBS-libstele-Unix    = ${LDLIBS_DL} ${LDLIBS_PTHREAD}
LDLIBS-libstele-Windows = -lws2_32 -lpsapi -ladvapi32
LDLIBS-stele_dlopen_test := -lstele
LDLIBS-stele_dlopen_test-Windows := -lws2_32 -lpsapi -ladvapi32
LDLIBS-stele_port_test := -lstele
LDLIBS-stele_port_test-Windows := -lws2_32 -lpsapi -ladvapi32

WASM_SRCS := src/stele_wasm_kernel.c src/stele_event.c src/stele_wq.c src/stele_job.c
WASM_GLOBAL_BASE := 2097152

PC_FILES := stele.pc
MK_SHARE_FILES := portable.mk portable-gnu.mk portable-bsd.mk include.mk bsd-vars.mk gnu-vars.mk bsd-post.mk gnu-post.mk cx.mk iso.mk glfw.mk service.mk wasm_alloc_shim.c Doxyfile Doxyfile-bin
MK_SCRIPT_EXEC := scripts/wasm-audit.sh
MK_SCRIPT_DATA := scripts/wasm-allowed-exports.lst
INSTALL_EXTRA_TARGETS += install-mk
UNINSTALL_EXTRA_PATHS += ${DESTDIR}${PREFIX}/share/ttypt/mk ${DESTDIR}${PREFIX}/lib/pkgconfig/ttypt-mk.pc ${DESTDIR}${PREFIX}/include/ttypt/include.mk ${DESTDIR}${PREFIX}/share/mk/ttypt/include.mk ${DESTDIR}${PREFIX}/include/ttypt/portable.mk ${DESTDIR}${PREFIX}/share/mk/ttypt/portable.mk
NPM_BUILD_DEPS := npm-stage

TEST_BIN_DIR := bin
TEST_SRC_DIR := tests
TESTS := test_iso_json test_stl_json test_stl_job test_file_lock
TEST_DEPS-test_iso_json := include/ttypt/iso_json.h
TEST_DEPS-test_stl_json := include/ttypt/stl_json.h
TEST_DEPS-test_stl_job  := include/ttypt/stl_job.h
TEST_DEPS-test_file_lock := include/ttypt/stele.h
TEST_CFLAGS := -O2
TEST_LDLIBS := -lstele
TEST_LDLIBS-test_stl_job = ${LDLIBS_PTHREAD}
TEST_ENV = PATH=./lib:$$PATH LD_LIBRARY_PATH=./lib

include mk/include.mk

install-mk: ${DESTDIR}${PREFIX}/lib/pkgconfig
	install -d "${DESTDIR}${PREFIX}/share/ttypt/mk" \
		"${DESTDIR}${PREFIX}/share/ttypt/mk/include/ttypt" \
		"${DESTDIR}${PREFIX}/share/ttypt/mk/scripts" \
		"${DESTDIR}${PREFIX}/include/ttypt" \
		"${DESTDIR}${PREFIX}/share/mk/ttypt"
	@fb="${PREFIX}"; [ -n "$$fb" ] || fb="/usr/local"; \
	for f in include.mk portable.mk; do \
		{ echo '_BSD := $${.CURDIR:C/.+/1/}'; \
		  echo '_PDIR_OK := $${.PARSEDIR:C/.+/1/}'; \
		  echo '_TTYPT_BSD_1 := $${.PARSEDIR}/../../share/ttypt/mk'; \
		  echo "_TTYPT_BSD_ := $$fb/share/ttypt/mk"; \
		  echo '_TTYPT_MPATH_1 := $${_TTYPT_BSD_$${_PDIR_OK}}'; \
		  echo '_TTYPT_MPATH_ := $$(dir $$(lastword $$(MAKEFILE_LIST)))../../share/ttypt/mk'; \
		  echo 'MPATH := $${_TTYPT_MPATH_$${_BSD}}'; \
		  echo 'include $${MPATH}/'"$$f"; } > "${DESTDIR}${PREFIX}/include/ttypt/$$f"; \
		{ echo '_BSD := $${.CURDIR:C/.+/1/}'; \
		  echo '_PDIR_OK := $${.PARSEDIR:C/.+/1/}'; \
		  echo '_TTYPT_BSD_1 := $${.PARSEDIR}/../../ttypt/mk'; \
		  echo "_TTYPT_BSD_ := $$fb/share/ttypt/mk"; \
		  echo '_TTYPT_MPATH_1 := $${_TTYPT_BSD_$${_PDIR_OK}}'; \
		  echo '_TTYPT_MPATH_ := $$(dir $$(lastword $$(MAKEFILE_LIST)))../../ttypt/mk'; \
		  echo 'MPATH := $${_TTYPT_MPATH_$${_BSD}}'; \
		  echo 'include $${MPATH}/'"$$f"; } > "${DESTDIR}${PREFIX}/share/mk/ttypt/$$f"; \
	done
	@for f in ${MK_SHARE_FILES}; do \
		install -m 644 "mk/$$f" "${DESTDIR}${PREFIX}/share/ttypt/mk/$$f" || exit 1; \
	done
	@for f in ${MK_SCRIPT_EXEC}; do \
		install -m 755 "mk/$$f" "${DESTDIR}${PREFIX}/share/ttypt/mk/$$f" || exit 1; \
	done
	@for f in ${MK_SCRIPT_DATA}; do \
		install -m 644 "mk/$$f" "${DESTDIR}${PREFIX}/share/ttypt/mk/$$f" || exit 1; \
	done
	@for h in ${HEADERS}; do \
		d="$${h%/*}"; \
		[ "$$d" != "$$h" ] && install -d "${DESTDIR}${PREFIX}/share/ttypt/mk/include/$$d"; \
		install -m 644 "include/$$h" "${DESTDIR}${PREFIX}/share/ttypt/mk/include/$$h" || exit 1; \
	done
	@ver="$$(sed -n '/^Version:[[:space:]]*/{ s///p; q; }' stele.pc)"; \
	if [ -n "${PREFIX}" ]; then \
		sed -e "s|^prefix=.*|prefix=${PREFIX}|" -e "s|@VERSION@|$$ver|" mk/ttypt-mk.pc.in > "${DESTDIR}${PREFIX}/lib/pkgconfig/ttypt-mk.pc.tmp"; \
	else \
		sed -e "s|@VERSION@|$$ver|" mk/ttypt-mk.pc.in > "${DESTDIR}${PREFIX}/lib/pkgconfig/ttypt-mk.pc.tmp"; \
	fi && install -m 644 "${DESTDIR}${PREFIX}/lib/pkgconfig/ttypt-mk.pc.tmp" "${DESTDIR}${PREFIX}/lib/pkgconfig/ttypt-mk.pc" && \
		rm -f "${DESTDIR}${PREFIX}/lib/pkgconfig/ttypt-mk.pc.tmp"

wasm: ${wasmtarget}
	@cp -f ${wasmtarget} htdocs/stele.wasm 2>/dev/null || true

test: all test-suite
	@set -e; for t in bin/stele_dlopen_test${EXE} bin/stele_port_test${EXE}; do \
		${TEST_ENV} ./$$t; \
	done

npm-stage:
	@mkdir -p npm/include/ttypt npm/dist npm/mk/scripts
	@cp -f include/ttypt/*.h npm/include/ttypt/
	@cp -f htdocs/stele-client.js npm/dist/client.js
	@cp -f stele.pc npm/stele.pc
	@for f in ${MK_SHARE_FILES}; do cp -f "mk/$$f" "npm/mk/$$f" || exit 1; done
	@for f in ${MK_SCRIPT_EXEC}; do install -m 755 "mk/$$f" "npm/mk/$$f" || exit 1; done
	@for f in ${MK_SCRIPT_DATA}; do cp -f "mk/$$f" "npm/mk/$$f" || exit 1; done

.PHONY: install-mk npm-stage
