# MK1 PC

PC / Mac / Linux front-end (SDL2) with an emulation core of the **Midway T-Unit** arcade board, for use with **your own** ROM of the game
*Mortal Kombat* (arcade, T-Unit rev 5.0 = `mk` in MAME). Independent fan project, see [DISCLAIMER.md](DISCLAIMER.md).

*(Español más abajo.)*

## ROMs — please read
**The ROMs are not included and are not provided.** You need the files of `mk.zip` (Mortal Kombat, T-Unit **rev 5.0**):

```
mkt-ug12.bin  mkt-ug14.bin  mkt-ug16.bin  mkt-ug17.bin  mkt-ug19.bin  mkt-ug20.bin  mkt-ug22.bin
mkt-uj12.bin  mkt-uj14.bin  mkt-uj16.bin  mkt-uj17.bin  mkt-uj19.bin  mkt-uj20.bin  mkt-uj22.bin
mks-u3.rom    mks-u12.rom   mks-u13.rom                       (sound; without them the game runs silent)
```

Other versions do not work. Files with other names (some MAME versions rename them) are recognised by their contents.

**`mk.zip` itself does not work: unzip it** and put the files that were *inside* it in a folder:

| System | Where the program looks |
|---|---|
| macOS | `~/Library/Application Support/mk1pc/mk1pc/roms`, or any folder you choose when the app asks |
| Windows | `roms\` next to `mk1pc.exe`, `%APPDATA%\mk1pc\mk1pc\roms`, or the folder you choose |
| Linux | `roms/` next to `mk1pc`, `~/.local/share/mk1pc/mk1pc/roms`, or `./mk1pc /path/to/folder` |

### First start (about 30 seconds, once)
Nothing of the game ships with this program. On the first start it builds, from your ROM, and stores in your user folder: a settings memory (CMOS) written by the
game itself, the **title screen** behind the main menu, the **stage pictures** of SELECT STAGE, the **Color Edit data** and the **window / Dock icon** (a character
portrait). The **menu fonts** are read from the game's graphics ROM every time it starts. A "PREPARING DATA FROM YOUR ROM" screen shows the progress.

## Download
Packages for Windows, macOS (10.15 or later, Intel; also runs on Apple Silicon through Rosetta) and Linux are built by GitHub Actions: see the **Releases** page
(or the *Actions* tab → *Build* → artifacts). macOS/Windows builds are not signed: macOS → right click → Open; Windows → More info → Run anyway.

## Features
What changed in each version: [CHANGELOG.md](CHANGELOG.md).

- Main menu (START on the title screen): ARCADE, VERSUS, PRACTICE (infinite life and time), COLOR EDIT, OPTION.
- VERSUS with stage selection: the seven stages, Goro's Lair and The Pit Bottom included, or RANDOM.
- Color Edit with live preview: your own colours for every fighter, kept in fades, fatalities and when frozen or electrocuted.
- Technical menu (ESC, F1 or the Guide button; keyboard, controller or mouse): free play, shadows, keys, reset.
- Pause (START in a fight) with the command list, sound test, options (difficulty, time limit, game speed, screen aspect, vsync and smoothing, buttons, audio...).
- Screenshots: F12 or Ctrl+S (Mac: Fn+F12 or Cmd+S). Options are saved automatically. PlayStation button symbols with PlayStation controllers.
- Character ranking, keyboard and game controller support, controller vibration, shadows at any opacity, hidden transition glitches, fixed crop of the edges.
- The command lists are in `src/cmdlist.h` (sources in [NOTICE.md](NOTICE.md)).

## Build
Everything is built by GitHub Actions (`.github/workflows/build.yml`). To build by hand you need CMake, a C++17 compiler and SDL2:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target mk1pc -j4
tools/make_mac_app.sh        # macOS:  builds/MK1 PC.app
tools/make_win.sh            # Windows (MSYS2 MINGW64): builds/MK1PC-win64.zip
tools/make_linux.sh          # Linux:  builds/MK1PC-linux-x86_64.tar.gz
```
More: [docs/MAC.md](docs/MAC.md), [docs/WINDOWS.md](docs/WINDOWS.md), [docs/MK1.md](docs/MK1.md).

## Credits and licence
BSD-3-Clause ([LICENSE](LICENSE)). Built on the TMS34010 / T-Unit work of **MAME**, the **ymfm** YM2151 emulator and the sound-board reference of
**[TriUnit Recomp](https://github.com/macielrecomp/triunit-recomp)** (BSD-3-Clause). Details in [NOTICE.md](NOTICE.md).

---

## Español
Interfaz para PC / Mac / Linux (SDL2) con un núcleo que emula la placa arcade **Midway T-Unit**, para usar con **tu propia** ROM de *Mortal Kombat*
(arcade, T-Unit rev 5.0 = `mk` en MAME). Proyecto independiente de aficionados.

**Las ROM no se incluyen.** Necesitas los archivos de `mk.zip` (rev 5.0, lista arriba). **El zip no sirve tal cual: descomprímelo** y pon los archivos
internos en la carpeta de ROMs (tabla de arriba), o elige esa carpeta cuando la app la pida.

La primera vez tarda unos 30 segundos: el programa crea, a partir de tu ROM, la pantalla de título, las imágenes de los escenarios (VERSUS deja elegir entre los
siete, con Goro's Lair y The Pit Bottom, o RANDOM), los datos de Color Edit y el icono (un retrato de personaje, fijo en la app si la compilas en tu Mac con tus
ROMs); las fuentes de los menús se leen de la ROM en cada arranque. Nada de eso viaja con el programa. Los paquetes se compilan en GitHub (pestaña *Releases*).
