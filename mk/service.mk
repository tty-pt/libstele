# Reusable cross-OS service installer for tty.pt daemons.
# Set SERVICE_NAME (and optionally SERVICE_RC_NAME, SERVICE_PLIST) before
# including ttypt/include.mk; install-services is wired into `install` automatically.

SERVICE_RC_NAME ?= ${SERVICE_NAME}
SERVICE_PLIST   ?= pt.tty.${SERVICE_NAME}.plist

.PHONY: install-services
install-services:
	@if [ -z "${SERVICE_NAME}" ]; then exit 0; fi; \
	svc="${SERVICE_NAME}"; rc="${SERVICE_RC_NAME}"; plist="${SERVICE_PLIST}"; \
	if [ "${uname}" = "Linux" ] || [ -d /run/systemd/system ]; then \
		echo "[INFO] Installing systemd services for $$svc..."; \
		install -d "${DESTDIR}${PREFIX}/lib/systemd/user"; \
		UNIT_PREFIX="$$(echo "${PREFIX}" | sed "s|^${HOME}|%h|")"; \
		sed "s|@PREFIX@|$${UNIT_PREFIX}|g" "services/systemd/$$svc.service" > "${DESTDIR}${PREFIX}/lib/systemd/user/$$svc.service"; \
		if [ -z "${DESTDIR}" ] && { [ -d "${HOME}/.config/systemd/user" ] || [ -n "$$(echo "${PREFIX}" | grep -E '^(${HOME}|~)')" ]; }; then \
			mkdir -p "${HOME}/.config/systemd/user"; \
			ln -sf "${PREFIX}/lib/systemd/user/$$svc.service" "${HOME}/.config/systemd/user/$$svc.service"; \
		fi; \
	fi; \
	if [ -d /etc/init.d ] || [ -x /sbin/openrc-run ] || [ "${distro}" = "alpine" ] || [ "${distro}" = "gentoo" ]; then \
		echo "[INFO] Installing OpenRC service for $$svc..."; \
		install -d "${DESTDIR}${PREFIX}/share/examples/openrc"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/openrc/$$svc" > "${DESTDIR}${PREFIX}/share/examples/openrc/$$svc"; \
		chmod 755 "${DESTDIR}${PREFIX}/share/examples/openrc/$$svc"; \
		if [ -z "${DESTDIR}" ] && [ -w /etc/init.d ]; then \
			install -m 755 "${DESTDIR}${PREFIX}/share/examples/openrc/$$svc" "/etc/init.d/$$svc"; \
		fi; \
	fi; \
	if [ "${uname}" = "FreeBSD" ] || [ "${uname}" = "NetBSD" ] || [ "${uname}" = "DragonFly" ]; then \
		echo "[INFO] Installing FreeBSD rc.d service for $$svc..."; \
		install -d "${DESTDIR}${PREFIX}/etc/rc.d" "${DESTDIR}${PREFIX}/share/examples/freebsd"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/freebsd/$$svc" > "${DESTDIR}${PREFIX}/share/examples/freebsd/$$svc"; \
		chmod 755 "${DESTDIR}${PREFIX}/share/examples/freebsd/$$svc"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/freebsd/$$svc" > "${DESTDIR}${PREFIX}/etc/rc.d/$$rc"; \
		chmod 755 "${DESTDIR}${PREFIX}/etc/rc.d/$$rc"; \
	elif [ "${uname}" = "OpenBSD" ]; then \
		echo "[INFO] Installing OpenBSD rc.d service for $$svc..."; \
		install -d "${DESTDIR}${PREFIX}/share/examples/rc.d"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/rc.d/$$rc" > "${DESTDIR}${PREFIX}/share/examples/rc.d/$$rc"; \
		chmod 755 "${DESTDIR}${PREFIX}/share/examples/rc.d/$$rc"; \
		if [ -z "${DESTDIR}" ] && [ -w /etc/rc.d ] && [ ! -f "/etc/rc.d/$$rc" ]; then \
			install -m 755 "${DESTDIR}${PREFIX}/share/examples/rc.d/$$rc" "/etc/rc.d/$$rc"; \
		fi; \
	elif [ "${uname}" = "Darwin" ]; then \
		echo "[INFO] Installing launchd service for $$svc..."; \
		install -d "${DESTDIR}${PREFIX}/share/launchd"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/launchd/$$plist" > "${DESTDIR}${PREFIX}/share/launchd/$$plist"; \
		if [ -z "${DESTDIR}" ] && [ -d "${HOME}/Library/LaunchAgents" ]; then \
			sed "s|@PREFIX@|${PREFIX}|g" "services/launchd/$$plist" > "${HOME}/Library/LaunchAgents/$$plist"; \
		fi; \
	elif [ "${SYS}" = "Windows" ]; then \
		echo "[INFO] Installing Windows services for $$svc..."; \
		install -d "${DESTDIR}${PREFIX}/share/windows"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/windows/$$svc.xml" > "${DESTDIR}${PREFIX}/share/windows/$$svc.xml"; \
		install -m 755 services/windows/install-service.ps1 "${DESTDIR}${PREFIX}/share/windows/install-$$svc-service.ps1"; \
	fi; \
	if [ -f "services/xdg/$$svc.desktop" ]; then \
		install -d "${DESTDIR}${PREFIX}/etc/xdg/autostart" "${DESTDIR}${PREFIX}/share/applications"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/xdg/$$svc.desktop" > "${DESTDIR}${PREFIX}/etc/xdg/autostart/$$svc.desktop"; \
		sed "s|@PREFIX@|${PREFIX}|g" "services/xdg/$$svc.desktop" > "${DESTDIR}${PREFIX}/share/applications/$$svc.desktop"; \
		if [ -z "${DESTDIR}" ] && { [ -d "${HOME}/.config/autostart" ] || [ -n "$$(echo "${PREFIX}" | grep -E '^(${HOME}|~)')" ]; }; then \
			mkdir -p "${HOME}/.config/autostart"; \
			sed "s|@PREFIX@|${PREFIX}|g" "services/xdg/$$svc.desktop" > "${HOME}/.config/autostart/$$svc.desktop"; \
		fi; \
	fi
