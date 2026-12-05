# Stellar VM

Stellar VM es un administrador gráfico de máquinas virtuales para GNU/Linux. Está escrito en C++20 con Qt 6 Widgets y usa libvirt para administrar QEMU/KVM. Las máquinas se registran en libvirt y sus datos se guardan en discos QCOW2 o RAW.

## Instalación

### Paquete `.deb`

Desde la raíz del proyecto, instala el [paquete amd64](build/packages/stellarvm_0.1.0_amd64.deb):

```bash
sudo apt install ./build/packages/stellarvm_0.1.0_amd64.deb
```

Abre **Stellar VM** desde el menú del escritorio o ejecuta `stellarvm`. El paquete se generó en Ubuntu 26.04; en versiones anteriores de Debian, Ubuntu o Linux Mint puede ser necesario compilar localmente para usar las bibliotecas de esa distribución.

### Versión portable

```bash
./portable/StellarVM-linux-x86_64/stellarvm
```

Puedes mover la carpeta [StellarVM-linux-x86_64](portable/StellarVM-linux-x86_64/) completa. Usa el lanzador `stellarvm` de la raíz de esa carpeta: configura las bibliotecas, los plugins Qt y el `qemu-img` incluidos.

El portable necesita una sesión gráfica y usa **libvirt y QEMU/KVM del anfitrión** para ejecutar las VMs. En sistemas con APT, el lanzador ofrece instalar los paquetes que falten; la autorización se solicita mediante PolicyKit y requiere un agente gráfico activo. Para comprobar los requisitos manualmente:

```bash
./portable/StellarVM-linux-x86_64/comprobar-dependencias.sh
```

## Uso básico

1. Pulsa **Nueva VM**, selecciona una ISO local y configura CPU, RAM y disco.
2. Selecciona la VM y pulsa **Iniciar**. La pestaña **Consola** muestra la pantalla del invitado por VNC. Puedes reconectar o activar pantalla completa.
3. Para un apagado normal, apaga desde el sistema invitado. El botón **Apagar** de Stellar VM fuerza el apagado después de pedir confirmación: se pueden perder datos sin guardar.
4. **Configurar** permite cambiar la RAM de una VM persistente apagada y sin estado guardado. Cerrar la consola no apaga la VM. Al cerrar Stellar VM, puedes dejar las VMs activas; al volver a abrir, se detectan desde libvirt.

**Eliminar** requiere que la VM esté apagada. Antes de confirmar, revisa la lista de archivos que se borrarán de `~/.local/share/libvirt/images`. Se elimina la definición de la VM y los archivos asociados que puedan borrarse de forma segura. Las ISO y los archivos ajenos a la VM se conservan; si se detectan discos compartidos o snapshots, la operación se bloquea.

La ventana principal recuerda su tamaño y posición. El tirador inferior derecho permite redimensionarla y el botón **ⓘ** abre **Acerca de Stellar VM**.

## Compilar y generar paquetes

Dependencias de compilación en Debian, Ubuntu y Linux Mint con Qt 6.4 o posterior:

```bash
sudo apt install build-essential cmake pkg-config qt6-base-dev qt6-tools-dev \
  libvirt-dev libvncserver-dev
cmake -S . -B build
cmake --build build -j"$(nproc)"
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
./build/stellarvm
```

Para ejecutar VMs desde la compilación local, instala también `qemu-system-x86`, `qemu-utils`, `libvirt-daemon-system`, `libvirt-daemon-driver-qemu` y `libvirt-clients`. Para UEFI se necesita `ovmf`; los iconos SVG requieren los plugins SVG de Qt.

```bash
# .deb (requiere dpkg-dev para calcular las dependencias)
cpack --config build/CPackConfig.cmake -B build/packages

# Portable: requiere qtpaths6, los plugins Qt, qemu-img y binutils.
# Usa una ruta de destino que todavía no exista.
./packaging/build-portable.sh ./build/stellarvm ./portable/StellarVM-nuevo
```

## Solución de problemas

- **Permiso denegado en `qemu:///system`:** Stellar VM intenta conectarse a `qemu:///session`. Los dos modos tienen inventarios de VMs separados. Comprueba a cuál tienes acceso con `virsh -c qemu:///system list --all` o `virsh -c qemu:///session list --all`. Ejecuta la interfaz como usuario normal.
- **La red `default` no existe en modo sesión:** las VMs nuevas usan NAT de usuario de QEMU. Para una VM existente con la red `default`, Stellar VM ofrece cambiar el adaptador al iniciarla. Si el invitado sigue sin conexión, comprueba dentro de él que Ethernet esté habilitada y reciba una IP por DHCP.
- **VNC se desconecta y la VM aparece con error:** revisa el estado con `virsh -c qemu:///session domstate NOMBRE --reason`. Si `journalctl -k` registra `Out of memory`, ajusta la RAM de la VM apagada o libera memoria del anfitrión antes de volver a arrancarla.

**Alcance actual:** la consola integrada usa VNC. La gestión de snapshots, el guardado de estado y la edición completa de hardware están pendientes.
