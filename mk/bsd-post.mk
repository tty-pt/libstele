# OpenBSD/FreeBSD/NetBSD make post-rules (included only when _BSD=1, after all:)
_SEEN_LIB_OBJ :=
.for _obj in ${LIB-obj-y}
.  if empty(_SEEN_LIB_OBJ:M${_obj})
_SEEN_LIB_OBJ += ${_obj}
CFLAGS-${_obj:S|^src/||:S/./-/g} += ${CFLAGS-LIB}
.  endif
.endfor
_SEEN_BIN_OBJ :=
.for _obj in ${BIN-obj-y}
.  if empty(_SEEN_BIN_OBJ:M${_obj})
_SEEN_BIN_OBJ += ${_obj}
CFLAGS-${_obj:S|^src/||:S/./-/g} += ${CFLAGS-BIN}
.  endif
.endfor
.for _t in ${TESTS}
${_TEST_BIN_PFX}${_t}${EXE}: ${_TEST_SRC_PFX}${_t}.c ${TEST_SRCS-${_t}} ${TEST_DEPS} ${TEST_DEPS-${_t}}
	@mkdir -p ${@D}
	${cc} -o $@ ${_TEST_SRC_PFX}${_t}.c ${TEST_SRCS-${_t}} ${CFLAGS} ${TEST_CFLAGS} ${TEST_CFLAGS-${_t}} ${LDFLAGS} ${TEST_LDFLAGS} ${TEST_LDLIBS} ${TEST_LDLIBS-${_t}}
.endfor
