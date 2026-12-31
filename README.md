# Budokai Tenkaichi 3 for PS3

**English** | [Español](#español)

A native port of **Dragon Ball Z: Budokai Tenkaichi 3** (PlayStation 2, USA release, SLUS-21678) to the
**PlayStation 3**, for consoles with HEN or CFW. It is the game's own code built for the PS3, with a renderer made
for its graphics chip; it is not an emulator.

**This repository and its releases contain no game data.** A small program for Windows and Linux makes the
installable PKG from your own image of the USA disc, on your own computer.

**[Download the latest version](https://github.com/Burgos100/BudokaiTenkaichi3-PS3/releases/latest)**

## What you get

- Fights and menus at 720p with smooth edges, aiming at 60 pictures a second, on a full or a split screen, in 16:9.
- A settings panel over the game, in English and Spanish: picture, effects, screen layout, volumes, game speed and
  controls. **L3 + R3** opens it, and you can choose another shortcut.
- Fight buttons of your choice, for each player.
- Online play against another PS3: quick match, or a lobby with a code. Both players need the same version and the same
  disc image. The consoles connect to each other directly, so each one sees the other's internet address.
- Updates from inside the game: about 9 MB, with a signature checked before anything changes. It connects to GitHub
  only when you ask.
- Your disc can be the original, a translation or a modified one, as long as it is based on the USA release.

## Install

You need a PS3 with HEN or CFW, the `.iso` of your USA disc, a 64-bit Windows 10/11 or Linux computer, a FAT32 USB
drive, and about 7 GB free on the console (9 with a translated disc).

1. Download the zip for your system from the [latest release](https://github.com/Burgos100/BudokaiTenkaichi3-PS3/releases/latest) and unpack all of it.
2. Open `bt3-make-pkg`, drop your ISO onto the window and click **Create PKG**.
3. Copy the PKG to the root of the USB drive.
4. On the PS3, with HEN on: **Game > Package Manager > Install Package Files > Standard**.
5. Open the game from the Game column.

`README.txt`, inside the zip, has the full guide in both languages.

**Already installed?** You do not need another PKG: open the panel and choose **Game > Check for updates**.

## Performance

Measured on a PS3 Slim with HEN, at 720p, with smooth edges and 60 pictures a second turned on:

| Fight | Average | Worst second |
|---|---:|---:|
| Full screen, automatic width (the default) | 57 to 59 fps | 32 fps |
| Split screen, automatic width | 58 fps | 30 fps |
| Split screen, fixed 1280x720 | 56 to 58 fps | 31 fps |

Automatic width draws between 960 and 1280 pixels across, as the scene allows. The fight itself advances 30 times a
second, as on the PS2; the port draws a picture in between.

## Known limits

- It is not a locked 60: big blows and energy beams can bring it down to about 30 for a moment.
- Tried only on a PS3 Slim with HEN. Fat, Super Slim and CFW consoles have not been tried.
- 1920x1080 works, but it is too slow to play (about 15 fps).
- Online play is a first version: with some strict routers two consoles cannot connect, and it does not cross with the PC port.
- There are no script mods, texture packs, or extra stages and songs. The PC port has those.

Found something else? [Open an issue](https://github.com/Burgos100/BudokaiTenkaichi3-PS3/issues) with the version, the characters, the stage
and, if you can, a photo.

## Build it

With Docker, from the root of the repository (Git Bash on Windows, or Linux):

```
docker build -t bt3-ps3 port/ps3/docker
bash port/ps3/dev/build.sh          # the program, for RPCS3
bash port/ps3/dev/build.sh pkg      # what the release puts in the PKG
```

The program that makes the PKG is built in its own image: see [port/setup/Dockerfile](port/setup/Dockerfile) and
[port/setup/ps3make.sh](port/setup/ps3make.sh).

| Path | Contents |
|---|---|
| `src/`, `include/` | The game's code, from the decompilation |
| `port/ps3/` | The PS3 side: renderer, video, sound, pads, settings panel, updates |
| `port/src/` | The code shared with the PC port |
| `port/setup/` | The program that makes the PKG (`ps3make*`, `ps3pkg.cpp`) and the PC port's setup |
| `docs/ps3/` | Notes and measurements of the PS3 port, in Spanish |
| `docs/port/`, `docs/` | Notes on the PC port and on the game |

## Credits

- [z3xox](https://github.com/z3xox/Tenkaichi3Decomp) and contributors: the PC port this is based on, and the
  [decompilation](https://github.com/z3xox/BT3-Decompiled) under it. For the PC version, go there.
- [Renzo-MGRR](https://github.com/Renzo-MGRR/Tenkaichi3Decomp): the PS3 port that this fork continues.
- [Burgos100](https://github.com/Burgos100): this fork, tested on a real console.

Made with the help of AI.

## Licence

The port's own code (everything under `port/` except `port/third_party/`, the setup, the build tools, and the changes
inside `#ifdef PORT` and `PORT_PS3`) is under the [GNU Affero General Public License, version 3](LICENSE)
(AGPL-3.0-only) in every commit after `06e4671` (2026-10-14). Up to and including that commit it was under the
[MIT licence](LICENSE-MIT), and that code, as it was then, stays available under MIT. Whoever passes the program on,
changed or not, has to offer its source under the same licence. The libraries in `port/third_party/` keep their own
licences.

The game's code in `src/` and `include/` comes from the decompilation and is not ours to license: it belongs to the
game's rights holders.

This is a free fan project, not affiliated with or endorsed by Bandai Namco, Spike or Sony. It exists for preservation,
study and interoperability. You need your own legally obtained copy of the game.

---

# Español

[English](#budokai-tenkaichi-3-for-ps3) | **Español**

Port nativo de **Dragon Ball Z: Budokai Tenkaichi 3** (PlayStation 2, versión de USA, SLUS-21678) para
**PlayStation 3** con HEN o CFW. Es el código del propio juego compilado para la PS3, con un dibujado hecho para su chip
gráfico; no es un emulador.

**Ni este repositorio ni sus versiones traen datos del juego.** Un programa chico para Windows y Linux arma el PKG
instalable con tu propia ISO del disco de USA, en tu propio computador.

**[Descargar la última versión](https://github.com/Burgos100/BudokaiTenkaichi3-PS3/releases/latest)**

## Qué trae

- Peleas y menús a 720p con bordes suaves, apuntando a 60 imágenes por segundo, en pantalla entera o dividida, en 16:9.
- Un panel de ajustes sobre el juego, en español y en inglés: imagen, efectos, distribución de la pantalla, volúmenes,
  velocidad y controles. Se abre con **L3 + R3**, y puedes elegir otro atajo.
- Botones de pelea a tu gusto, por jugador.
- Juego en línea contra otra PS3: partida rápida, o una sala con código. Los dos necesitan la misma versión y la misma
  ISO. Las consolas se conectan directo entre ellas, así que cada una ve la dirección de internet de la otra.
- Actualizaciones desde el mismo juego: unos 9 MB, con una firma que se comprueba antes de cambiar nada. Solo se conecta
  a GitHub cuando tú lo pides.
- Tu disco puede ser el original, una traducción o uno modificado, siempre que venga de la versión de USA.

## Cómo se instala

Necesitas una PS3 con HEN o CFW, la `.iso` de tu disco de USA, un computador de 64 bits con Windows 10/11 o Linux, un
pendrive FAT32 y unos 7 GB libres en la consola (9 con un disco traducido).

1. Baja el zip de tu sistema desde la [última versión](https://github.com/Burgos100/BudokaiTenkaichi3-PS3/releases/latest) y descomprímelo completo.
2. Abre `bt3-make-pkg`, arrastra tu ISO a la ventana y aprieta **Crear PKG**.
3. Copia el PKG a la raíz del pendrive.
4. En la PS3, con HEN activado: **Juego > Package Manager > Install Package Files > Standard**.
5. Abre el juego desde la columna Juego.

`README.txt`, dentro del zip, trae la guía completa en los dos idiomas.

**¿Ya lo tienes instalado?** No necesitas otro PKG: abre el panel y elige **Juego > Buscar actualización**.

## Rendimiento

Medido en una PS3 Slim con HEN, a 720p, con bordes suaves y las 60 imágenes por segundo activadas:

| Pelea | Promedio | Peor segundo |
|---|---:|---:|
| Pantalla entera, ancho automático (así viene) | 57 a 59 fps | 32 fps |
| Pantalla dividida, ancho automático | 58 fps | 30 fps |
| Pantalla dividida, 1280x720 fijo | 56 a 58 fps | 31 fps |

El ancho automático dibuja entre 960 y 1280 píxeles de ancho, según lo que permita la escena. La pelea avanza 30 veces
por segundo, como en la PS2; el port dibuja una imagen intermedia.

## Limitaciones conocidas

- Los 60 no son fijos: los golpes grandes y los rayos de energía pueden bajarlo a unos 30 por un momento.
- Solo se ha probado en una PS3 Slim con HEN. Faltan la Fat, la Super Slim y las consolas con CFW.
- 1920x1080 funciona, pero es muy lento para jugar (unos 15 fps).
- El juego en línea es una primera versión: con algunos routers estrictos dos consolas no se logran conectar, y no se cruza con el port de PC.
- No hay mods, paquetes de texturas, ni escenarios o canciones extra. El port de PC sí los tiene.

¿Encontraste otra cosa? [Abre un reporte](https://github.com/Burgos100/BudokaiTenkaichi3-PS3/issues) con la versión, los personajes, el
escenario y, si puedes, una foto.

## Más información

Cómo compilarlo, los créditos y la licencia están en la parte en inglés: [Build it](#build-it), [Credits](#credits) y
[Licence](#licence). Las notas y medidas del port están en español en [docs/ps3](docs/ps3).

Proyecto de aficionados, gratis y hecho con ayuda de IA, sin relación con Bandai Namco, Spike ni Sony. Necesitas tu propia
copia legal del juego.
