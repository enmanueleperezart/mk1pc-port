# MK1 en macOS: app `.app`

## Crear la app
```
git clone https://github.com/<user>/mk1pc-port.git ~/mk1pc; cd ~/mk1pc
chmod +x tools/make_mac_app.sh
tools/make_mac_app.sh          # genera builds/MK1 PC.app
tools/make_mac_app.sh --dmg    # ademas builds/MK1PC.dmg
```
Necesita cmake, las herramientas de linea de comandos de Xcode y SDL2 (framework o dylib; el script lo detecta con `otool -L` y lo copia dentro de la app, asi la app no depende de nada instalado). Si SDL2 es un framework fuera de las rutas habituales: `SDL2_FRAMEWORK=/ruta/SDL2.framework tools/make_mac_app.sh`.

Contenido: `Contents/MacOS/mk1pc`, `Contents/Frameworks/SDL2`, `Contents/Resources/{AppIcon.icns}`. La firma es ad-hoc: la primera vez, clic derecho > Abrir.

## ROMs
Las ROMs no van dentro de la app y `mk.zip` hay que DESCOMPRIMIRLO (valen los archivos de dentro). Al abrirla se buscan, en este orden: argumento, carpeta guardada, `~/Library/Application Support/mk1pc/mk1pc/roms`, `roms/` junto al programa. Si no estan, aparece un selector de carpeta (la de los archivos internos de `mk.zip`, descomprimido) y la eleccion se guarda en `mk1pc.ini`.

## Datos del usuario
`~/Library/Application Support/mk1pc/mk1pc/`: `mk1pc.ini` (opciones, mapa de botones, colores), `cmos_mk1.bin` (puntuaciones/ajustes del arcade), `screenshots/`, y los datos creados desde tu ROM la primera vez (`title_mk1.bin`, `stages.bin`, `colors_mk1.bin`, `gen_cmos.bin`, `rom_icon.png`). Se puede borrar para reiniciar.

## Windows
Ver `docs/WINDOWS.md`.
