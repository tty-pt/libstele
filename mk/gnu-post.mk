# GNU Make post-rules (included only when _BSD is empty, after all:)
$(foreach _obj,$(sort ${LIB-obj-y}),$(eval CFLAGS-$(subst .,-,$(patsubst src/%,%,${_obj})) += $${CFLAGS-LIB}))
$(foreach _obj,$(sort ${BIN-obj-y}),$(eval CFLAGS-$(subst .,-,$(patsubst src/%,%,${_obj})) += $${CFLAGS-BIN}))

define _TTYPT_TEST_RULE
${_TEST_BIN_PFX}$(1)${EXE}: ${_TEST_SRC_PFX}$(1).c $${TEST_SRCS-$(1)} $${TEST_DEPS} $${TEST_DEPS-$(1)}
	@mkdir -p $$(@D)
	$${cc} -o $$@ ${_TEST_SRC_PFX}$(1).c $${TEST_SRCS-$(1)} $${CFLAGS} $${TEST_CFLAGS} $${TEST_CFLAGS-$(1)} $${LDFLAGS} $${TEST_LDFLAGS} $${TEST_LDLIBS} $${TEST_LDLIBS-$(1)}
endef
$(foreach _t,${TESTS},$(eval $(call _TTYPT_TEST_RULE,${_t})))
