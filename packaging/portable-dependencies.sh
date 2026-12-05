#!/bin/sh
# Comprueba los componentes del anfitrión que no incluye Stellar VM portable.
set -eu

paquetes() {
    printf '%s\n' qemu-system-x86 libvirt-daemon-system libvirt-daemon-driver-qemu libvirt-clients
}

faltantes() {
    if [ ! -x /usr/bin/apt-get ] || [ ! -x /usr/bin/dpkg-query ]; then
        printf 'La instalación automática requiere un anfitrión con APT y dpkg.\n' >&2
        return 3
    fi
    for paquete in $(paquetes); do
        estado=$(/usr/bin/dpkg-query -W -f='${db:Status-Status}' "$paquete" 2>/dev/null) || estado=
        if [ "$estado" != installed ]; then printf '%s\n' "$paquete"; fi
    done
}

case "${1:-}" in
    --paquetes) paquetes; exit ;;
    --faltantes) faltantes; exit ;;
    --instalar)
        pendientes=$(faltantes) || exit "$?"
        [ -n "$pendientes" ] || exit 0
        if [ ! -x /usr/bin/pkexec ]; then
            printf 'Falta pkexec. Instale el paquete pkexec y use una sesión gráfica con agente PolicyKit, o instale los paquetes de forma manual.\n' >&2
            exit 3
        fi
        # Los argumentos provienen solo de la lista fija de paquetes de arriba.
        set -f
        set -- $pendientes
        exec /usr/bin/pkexec --disable-internal-agent /usr/bin/apt-get install --yes --no-remove -- "$@"
        ;;
    '')
        if [ "$#" -eq 0 ]; then :; else exit 2; fi
        ;;
    *)
        printf 'Uso: %s [--paquetes | --faltantes | --instalar]\n' "$0" >&2
        exit 2
        ;;
esac

faltan=0
printf 'Sistema: %s %s\n' "$(uname -s)" "$(uname -m)"
if [ "$(uname -s)" != Linux ] || [ "$(uname -m)" != x86_64 ]; then
    printf 'Esta compilación portable requiere Linux x86_64.\n'
    faltan=1
fi

if [ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    printf 'No se detecta una sesión gráfica X11 o Wayland.\n'
    faltan=1
else
    printf 'Sesión gráfica detectada.\n'
fi

if command -v qemu-system-x86_64 >/dev/null 2>&1; then
    printf 'QEMU del anfitrión: disponible.\n'
else
    printf 'No se encuentra qemu-system-x86_64 (paquete qemu-system-x86).\n'
    faltan=1
fi

if command -v virsh >/dev/null 2>&1; then
    conectado=0
    for uri in qemu:///system qemu:///session; do
        if detalle=$(timeout 5s virsh -c "$uri" list --all 2>&1); then
            printf 'libvirt %s: accesible.\n' "$uri"
            conectado=1
        else
            printf 'libvirt %s: no accesible.\n%s\n' "$uri" "$detalle"
        fi
    done
    if [ "$conectado" -eq 0 ]; then faltan=1; fi
else
    printf 'No se encuentra virsh (paquete libvirt-clients); no se pudo comprobar libvirt.\n'
    faltan=1
fi

if [ -c /dev/kvm ] && [ -r /dev/kvm ] && [ -w /dev/kvm ]; then
    printf 'KVM: /dev/kvm accesible para este usuario.\n'
else
    printf 'KVM: /dev/kvm no accesible para este usuario; revise permisos o use emulación si su configuración la admite.\n'
fi

printf '\nDebian, Ubuntu y Linux Mint — paquetes del anfitrión:\n'
printf '  sudo apt install qemu-system-x86 libvirt-daemon-system libvirt-daemon-driver-qemu libvirt-clients\n'
printf '  Opcional: ovmf para UEFI; swtpm para TPM virtual.\n'
exit "$faltan"
