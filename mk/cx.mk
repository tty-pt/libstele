# Portable .cx transpiler suffix rules (GNU Make 4+ & BSD bmake & OpenBSD make)
CX ?= cx

.SUFFIXES: .cx .cx.c .cx.h

.cx.cx.c:
	${CX} $< -o $@

.cx.cx.h:
	${CX} --emit-header $@ $<
