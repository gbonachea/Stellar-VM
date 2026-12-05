#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
binary=$(realpath "${1:-$root/build/stellarvm}")
destination=$(realpath -m "${2:-$root/portable/StellarVM-linux-$(uname -m)}")
plugins=$(qtpaths6 --query QT_INSTALL_PLUGINS)
helper=$(command -v qemu-img)
loader=$(LC_ALL=C readelf -lW "$binary" | sed -n 's/.*Requesting program interpreter: \(.*\)]/\1/p')

if [[ ! -x "$binary" || ! -x "$loader" ]]; then
    echo "No se encontró el ejecutable de Stellar VM o su cargador ELF." >&2
    exit 1
fi
if [[ -e "$destination" || -L "$destination" ]]; then
    echo "La carpeta de destino ya existe: $destination" >&2
    exit 1
fi

mkdir -p -- "$(dirname "$destination")"
stage=$(mktemp -d -- "$(dirname "$destination")/.stellarvm-portable.XXXXXX")
trap 'rm -rf -- "$stage"' EXIT
install -d "$stage"/{bin,lib,plugins,fonts,licenses}
install -m 755 "$binary" "$stage/bin/stellarvm"
install -m 755 "$helper" "$stage/bin/qemu-img.bin"
install -m 755 "$loader" "$stage/lib/$(basename "$loader")"
install -m 755 "$root/packaging/portable-dependencies.sh" "$stage/comprobar-dependencias.sh"

declare -A packages=() package_by_path=()
# Index package manifests once instead of reopening the package database for every ELF.
while IFS=$'\t' read -r path package; do
    package_by_path["$path"]=$package
done < <(awk '/\/(lib|bin|fonts)\// && !seen[$0]++ {
    package=FILENAME
    sub(/^.*\//, "", package)
    sub(/(:[^.]+)?\.list$/, "", package)
    print $0 "\t" package
}' /var/lib/dpkg/info/*.list)

record_license() {
    local owner=${package_by_path["$1"]:-}
    # Debian's package database may record either spelling on merged-/usr hosts.
    if [[ -z "$owner" && "$1" == /usr/* ]]; then
        owner=${package_by_path["${1#/usr}"]:-}
    fi
    if [[ -n "$owner" ]]; then packages["$owner"]=1; fi
}

copy_dependencies() {
    local object=$1 listing library
    listing=$(LC_ALL=C ldd "$object")
    if grep -q 'not found' <<< "$listing"; then
        echo "Dependencias sin resolver en $object:" >&2
        echo "$listing" >&2
        exit 1
    fi
    while IFS= read -r library; do
        [[ -n "$library" ]] || continue
        [[ ! -e "$stage/lib/$(basename "$library")" ]] || continue
        install -m 755 "$library" "$stage/lib/$(basename "$library")"
        record_license "$library"
    done < <(awk '$2 == "=>" && $3 ~ /^\// { print $3 } $1 ~ /^\// { print $1 }' <<< "$listing")
    record_license "$object"
}

copy_dependencies "$binary"
copy_dependencies "$helper"
record_license "$loader"

for plugin in platforms/libqxcb.so platforms/libqwayland.so \
              platforms/libqwayland-egl.so platforms/libqwayland-generic.so \
              platforms/libqoffscreen.so platforms/libqminimal.so \
              imageformats/libqsvg.so imageformats/libqjpeg.so iconengines/libqsvgicon.so; do
    [[ -f "$plugins/$plugin" ]] || continue
    install -D -m 755 "$plugins/$plugin" "$stage/plugins/$plugin"
    copy_dependencies "$plugins/$plugin"
done
for plugin in "$plugins"/wayland-decoration-client/*.so \
              "$plugins"/wayland-shell-integration/*.so \
              "$plugins"/wayland-graphics-integration-client/*.so; do
    [[ -f "$plugin" ]] || continue
    install -D -m 755 "$plugin" "$stage/plugins/${plugin#"$plugins/"}"
    copy_dependencies "$plugin"
done
for plugin in platforms/libqxcb.so imageformats/libqsvg.so iconengines/libqsvgicon.so; do
    [[ -f "$stage/plugins/$plugin" ]] || { echo "Falta el plugin Qt $plugin." >&2; exit 1; }
done

for font in /usr/share/fonts/truetype/noto/NotoSans-{Regular,Medium,SemiBold,Bold}.ttf \
            /usr/share/fonts/truetype/dejavu/DejaVuSans{,-Bold}.ttf; do
    [[ -f "$font" ]] || continue
    install -m 644 "$font" "$stage/fonts/"
    record_license "$font"
done
for package in "${!packages[@]}"; do
    copyright="/usr/share/doc/$package/copyright"
    [[ ! -f "$copyright" ]] || install -m 644 "$copyright" "$stage/licenses/$package.txt"
done

printf '[Paths]\nPrefix=..\nPlugins=plugins\n' > "$stage/bin/qt.conf"
cat > "$stage/fonts.conf" <<'XML'
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">
<fontconfig>
  <dir prefix="relative">fonts</dir>
  <cachedir prefix="xdg">fontconfig</cachedir>
</fontconfig>
XML

cat > "$stage/stellarvm" <<'SH'
#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
export PATH="$here/bin:$PATH"
export STELLARVM_PORTABLE_PLUGINS="$here/plugins"
export STELLARVM_PORTABLE_CHECK="$here/comprobar-dependencias.sh"
export QT_QPA_PLATFORM_PLUGIN_PATH="$here/plugins/platforms"
export QT_STYLE_OVERRIDE=Fusion
unset QT_QPA_PLATFORMTHEME
export FONTCONFIG_FILE="$here/fonts.conf"
exec "$here/lib/@LOADER@" --inhibit-cache --library-path "$here/lib" "$here/bin/stellarvm" "$@"
SH
cat > "$stage/bin/qemu-img" <<'SH'
#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P)
exec "$here/lib/@LOADER@" --inhibit-cache --library-path "$here/lib" "$here/bin/qemu-img.bin" "$@"
SH
sed -i "s/@LOADER@/$(basename "$loader")/g" "$stage/stellarvm" "$stage/bin/qemu-img"
chmod 755 "$stage/stellarvm" "$stage/bin/qemu-img"

cat > "$stage/LEEME.txt" <<'TEXT'
Stellar VM portable para GNU/Linux

Ejecute ./stellarvm desde esta carpeta o con su ruta completa. Mantenga juntos
el lanzador, bin, lib, plugins y fonts al mover la carpeta. Use el lanzador
exterior en lugar de bin/stellarvm.

Incluye el cargador y las bibliotecas de ejecución recopiladas en la máquina
de compilación, los plugins Qt, las fuentes y qemu-img. No necesita instalar
estos componentes por separado en un equipo compatible.

Requiere Linux de la misma arquitectura y una sesión gráfica compatible.
La ejecución de VMs usa libvirt y QEMU/KVM del anfitrión, así como sus permisos,
redes, almacenamiento y firmware. El paquete no instala ni inicia un servicio
libvirt propio. El kernel, dispositivos y servidor gráfico son los del equipo.
Las preferencias siguen guardándose en la ubicación habitual de usuario.

Ejecute ./comprobar-dependencias.sh para comprobar los requisitos del anfitrión
y ver qué paquetes corresponden en Debian, Ubuntu y Linux Mint.
Al iniciar, Stellar VM ofrece instalar los paquetes que falten en sistemas APT.
La instalación requiere un agente gráfico de PolicyKit y autorización del usuario.
TEXT

chmod 755 "$stage"
mv -T -- "$stage" "$destination"
trap - EXIT
printf 'Portable: %s\n' "$destination"
