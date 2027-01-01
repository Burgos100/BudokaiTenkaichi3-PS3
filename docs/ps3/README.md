# Port de PS3: índice y rumbo

| Documento | Para qué |
|---|---|
| [consola.md](consola.md) | Probar el juego en una PS3 real |
| [CONTROLES.md](CONTROLES.md) | Controles de pelea |
| [ONLINE.md](ONLINE.md) | Juego en línea y su servicio de partidas |
| [render3d.md](render3d.md) | Cómo dibuja el RSX y sus ajustes |
| [rendimiento.md](rendimiento.md) | Medidas de la consola, por prueba |
| [float.md](float.md) | Aritmética de la PS2 en el PPU |
| [MEJORAS-PC.md](MEJORAS-PC.md) | Qué se trajo del port de PC |
| [PLAN.md](PLAN.md) | Plan original, al 22-dic-2026 (historia) |
| [TAREAS-CODEX.md](TAREAS-CODEX.md) | Tareas hechas y pendientes |

## Qué es nativo y qué sigue traducido

El juego no se traduce mientras corre: es C descompilado, compilado para el PPU. Lo que queda de la PS2 es:

| Capa | Dónde | Cuándo actúa |
|---|---|---|
| Punteros de 32 bits y floats de la PS2 | `port/tools/ps3.py`, `lower271.cpp`, `ps2float.py` | al compilar |
| Listas gráficas VIF/GIF y estado del GS | `port/src/gs/gs_vu1.c`, `gs_core.c` → `port/ps3/gs_rsx3d.c` | en cada imagen |
| Orden de bytes de los archivos del disco | `port/ps3/le/` | al cargar |

## Rumbo propuesto

**Nativo: mismo repositorio, por partes.** Ni otro repositorio ni una rama larga: las dos versiones comparten juego, sonido,
mandos, panel, online y PKG. Cada sistema que deje de pasar por VIF/GIF entra a `main` desde una rama corta, con un ajuste
para volver al camino anterior y una medida de la consola. Orden: escenario, luchadores, efectos, HUD.

**60 reales: no por ahora.** La pelea no tiene paso de tiempo (`docs/systems/combat.md`): velocidades, animaciones, esperas e IA
cuentan pasos de 1/30 s. Quitar la traducción gráfica puede aliviar al procesador, pero no cambia eso. Antes: sostener los 60
con imagen intermedia y probar `late_input=1` en la consola.

**Launcher: dentro del mismo EBOOT**, en una rama `launcher`. Una pantalla antes de fijar `root` en `port/ps3/main_ps3.c`. Necesita:

1. Leer de la ISO: `plat_file.c` abre hoy los AFS de una carpeta (`Port_DiscRoot`); hay que sumar el inicio del archivo dentro de la ISO.
2. `fingerprint.bin` y partida guardada por ISO. Hoy hay uno solo de cada uno (`plat_fprint.c`, `plat_mc.c`).
3. Rechazar lo que no sea SLUS-21678, como hace `port/setup/ps3make.cpp`.

Un solo título instalado (`BT3P00001`) evita que los PKG se pisen. El código del juego va compilado: una ISO modificada cambia sus
datos, no el código de su ejecutable.

## Ramas y versiones

- `main`: lo que se publica. Lo demás, en ramas cortas que se borran al integrarse.
- `ps3-v*`: versiones de PS3. Las `v0.1.*` vienen del port de PC.
