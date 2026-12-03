# OpenBSD/FreeBSD/NetBSD make dialect helpers for portable.mk
.if !empty(add-prefix-glob)
add-prefix-dirs != for p in ${add-prefix-glob}; do [ -d "$$p" ] && echo "$$p"; done || true
.else
add-prefix-dirs :=
.endif

_PC_CANDS := ${add-prefix} ${add-prefix-dirs} ${PREFIX}
.if !empty(_PC_CANDS)
PKG_CONFIG_PATH_EXTRA != out=""; for d in ${_PC_CANDS}; do [ -n "$$d" ] && [ -d "$$d/lib/pkgconfig" ] && out="$${out:+$${out}:}$$d/lib/pkgconfig"; done; [ -n "$$PKG_CONFIG_PATH" ] && out="$${out:+$${out}:}$$PKG_CONFIG_PATH"; echo "$$out"
.else
PKG_CONFIG_PATH_EXTRA := ${PKG_CONFIG_PATH}
.endif

.if !defined(WASI_CC)
.  if !empty(NEED_WASI_CC) || !empty(WASM_SRCS) || !empty(WASM_LIB_SRCS)
WASI_CC != command -v clang-18 2>/dev/null || echo clang
.  else
WASI_CC := clang
.  endif
.endif
