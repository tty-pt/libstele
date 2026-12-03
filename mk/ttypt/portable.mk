_BSD := ${.CURDIR:C/.+/1/}
_TTYPT_MPATH-  = $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))/..
_TTYPT_MPATH-1 =
_TTYPT_MPATH_INIT := ${_TTYPT_MPATH-${_BSD}}
MPATH ?= ${_TTYPT_MPATH_INIT}
MPATH != if [ -n "${MPATH}" ] && [ -f "${MPATH}/portable.mk" ]; then echo "${MPATH}"; elif [ -f "mk/portable.mk" ]; then echo "mk"; elif [ -f "../libstele/mk/portable.mk" ]; then echo "../libstele/mk"; elif [ -f "../../external/libstele/mk/portable.mk" ]; then echo "../../external/libstele/mk"; elif [ -f "${HOME}/.local/share/ttypt/mk/portable.mk" ]; then echo "${HOME}/.local/share/ttypt/mk"; elif [ -f "/usr/local/share/ttypt/mk/portable.mk" ]; then echo "/usr/local/share/ttypt/mk"; else echo "/usr/share/ttypt/mk"; fi
include ${MPATH}/portable.mk
