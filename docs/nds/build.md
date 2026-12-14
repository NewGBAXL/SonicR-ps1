# Compilar el port de Nintendo DS

## Cadena de herramientas recomendada: BlocksDS (2026-12-13)

Con devkitPro + libnds 2.x el programa compilaba y enlazaba, pero se caía al arrancar (salto a la memoria ITCM sin
cargar, dentro de `consoleDemoInit`). La plantilla del propietario (`flyingtomato26671/DS-Temp`) usa **BlocksDS** y sí
produce ROMs que arrancan, así que el `Makefile` ahora **prefiere BlocksDS** y deja devkitPro como alternativa.

```bash
export BLOCKSDS=/opt/wonderful/thirdparty/blocksds/core    # o /opt/blocksds/core; el que use tu DS-Temp
make -C source/nds clean && make -C source/nds             # -> source/nds/build/sonicr.nds
```

`make` elige solo: si existe `$BLOCKSDS/sys/crts/ds_arm9.specs` usa `Makefile.blocksds`; si no, `Makefile.devkitpro`
(se puede forzar con `NDS_TOOLCHAIN=devkitpro`). La lista de archivos y las definiciones del juego están en
`Makefile.common`. Para probar solo un tramo del arranque: `make EXTRA_CFLAGS=-DNDS_HALT_AFTER=N` (ver
`platform_nds.c`). Las secciones siguientes describen el camino de devkitPro.

Estado: la fase N0 **nunca se ha compilado con un devkitARM real**; es esperable que la primera compilación pida
arreglos pequeños. Si falla, copia el error completo (compilador o linker) y se corrige.

## 1. Instalar devkitPro (una vez)

Guía oficial: <https://devkitpro.org/wiki/Getting_Started>. Resumen:

- **Windows**: instalador de devkitPro; después abre el shell **MSYS2** que instala (no `cmd`).
- **macOS**: paquete `.pkg` de devkitPro.
- **Linux / WSL**: instala el `.deb` de `devkitpro-pacman` (releases de GitHub de devkitPro) con `sudo dpkg -i`.

Luego, con el gestor de paquetes de devkitPro, instala el grupo de la DS (en Windows/MSYS2 el comando es `pacman`, en
Linux/macOS `dkp-pacman`):

```bash
sudo dkp-pacman -Syu
sudo dkp-pacman -S nds-dev      # devkitARM, libnds, libfat, ndstool, maxmod, ...
```

## 2. Variables de entorno

```bash
export DEVKITPRO=/opt/devkitpro            # en Windows/MSYS2: /opt/devkitpro también
export DEVKITARM=$DEVKITPRO/devkitARM
```

## 3. Obtener la rama y compilar

```bash
git clone -b nds https://github.com/flyingtomato26671/sonicr-ps1.git
cd sonicr-ps1
make -C source/nds
```

Resultado: `source/nds/build/sonicr.nds`. `make -C source/nds clean` borra lo compilado.

Comprobación sin devkitPro (solo gcc del sistema): `make -C source/nds host-check` debe terminar con
`OK: only platform_nds.c symbols remain undefined (11)`.

## 4. Probarlo

Con un emulador (melonDS o DeSmuME) o en una consola con flashcard. En esta fase el juego **no dibuja ni suena nada**:
el resultado correcto es que el `.nds` arranque sin cuelgue ni pantalla de error.

Los datos del juego **no van dentro del `.nds`**: copia tu propia carpeta de datos de Sonic R a la raíz de la tarjeta
como `sonicr/` (es decir `fat:/sonicr/BIN`, `GENERAL`, `ISLAND`, …). `fatInitDefault()` necesita que la ROM esté
parcheada con DLDI (las flashcards lo hacen solas; en melonDS activa la tarjeta SD / DLDI en sus ajustes). Si la
tarjeta no se detecta, `platform_init` devuelve error y el juego sale: es el primer sitio donde mirar.

## 5. Si algo falla

| Síntoma | Probable causa |
|---|---|
| `Set DEVKITARM first` | falta el `export` del paso 2 |
| no encuentra `ds_rules` | `DEVKITARM` apunta a un sitio equivocado |
| error en `TIMER_*`, `scanKeys`, `fatInitDefault`, `glInit` | cambio de nombre en tu versión de libnds (arreglo de una línea en `source/nds/src/platform_nds.c`) |
| `make` compila pero no genera `.nds` | la regla `%.nds` de tu `ds_rules` difiere; pega el final de la salida |
| `#error "This header file is only for NDS ARM9 or ARM7"` / `calico.h: No such file` | libnds 2.x (calico) necesita su archivo de specs también al compilar; el Makefile lo detecta por `$DEVKITPRO/calico/share/ds9.specs` (comprueba que exista). Si sigue fallando, pega el comando completo de `gcc` que muestra `make` |
| pantalla negra sin error | esperado en N0 |
