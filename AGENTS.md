# Port de Budokai Tenkaichi 3 a PS3: reglas para Codex

Este archivo es para el port de PS3. El dueño habla español de Chile: respóndele en español, breve, claro y sin tecnicismos de más.

**Meta:** pantalla dividida a 720p, 60 imágenes por segundo y bordes suaves, las tres cosas a la vez, en una PS3 Slim real. Solo cuenta un
registro de su consola. No la des por lograda con una estimación ni con RPCS3.

**Qué hacer:** la primera tarea sin terminar de `docs/ps3/TAREAS-CODEX.md`. Ahí se anota también lo hecho.

**Si al partir hay cambios sin commit** (aparte de `.recomp.json`), son de un turno que se cortó por límite de uso, casi siempre de la primera tarea
pendiente: revísalos con `git diff` y sigue desde ahí.

**Si el dueño te habla en un chat** mientras las tareas corren solas (`port/build/codex/seguir.sh`), hay otro Codex en esta misma carpeta: responde, y lo
que pida hacer anótalo como tarea nueva `— PENDIENTE` en la lista (el otro la toma sola). Programa tú solo si el otro está detenido.

**Carpeta del USB sin Claude:** solo si el dueño lo pide en el chat y no quedan cambios sin commit. `bash port/ps3/dev/build.sh usb-update`, probar en
RPCS3, y copiar solo `EBOOT.BIN` y `EBOOT.BIN.dat` de `port/build/ps3/usb-update/GAMES/BT3/PS3_GAME/USRDIR` a la misma ruta de `F:`, guardando antes los
dos que había en `port/build/pruebas/usb-anterior/` y comprobando la copia. Nada más de `F:` se toca.

## Quién hace qué

- **Codex** programa, prueba en RPCS3 y deja commits en la rama `ps3/codex`.
- **Claude** arma la carpeta del USB con lo que quede en esa rama. No la armes tú (salvo lo de arriba) ni toques `C:\Users\lucas\Desktop\BT3-para-USB`.
- **El dueño** prueba en su PS3 y trae el registro.

Agentes en `.codex/agents/`. Pídelos por su nombre, de a uno: escriben en la misma carpeta y solo cabe un RPCS3 a la vez.

| Agente | Para qué |
|---|---|
| `ps3_render` | Chip gráfico: tamaños de la escena, pasadas, sombreadores |
| `ps3_ppu` | Procesador: texturas, estados, ritmo, tamaño automático |
| `ps3_pruebas` | Compilar, correr en RPCS3 y comparar capturas. No corrige |
| `ps3_revisor` | Revisar el cambio antes del commit. No corrige |

Orden de cada tarea: el que programa → `ps3_pruebas` → `ps3_revisor` → arreglar lo que salga → commit → anotar en la lista.

## Qué leer

- `docs/ps3/rendimiento.md` (medidas) y `docs/ps3/render3d.md` (cómo dibuja y sus ajustes). `docs/ps3/PLAN.md` solo si hace falta historia.
- `port/ps3/gs_rsx3d.c` (dibujo), `ps3video.c` (pantalla y 60), `ps3diag.c` (registro), `ps3panel.c` (panel L3+R3), `port/src/gs/gs_core.c`
  (texturas y paletas, común con el PC), `port/include/ps3parts.h` (opciones del chip).

## Órdenes

Desde la raíz del repositorio, con Docker Desktop abierto. Compilar tarda unos 90 s y el registro queda en `port/build/ps3-build.log`.

```
bash port/ps3/dev/build.sh
pwsh port/ps3/dev/pruebas/probar.ps1 -Build base -Label base720 -Set "scene_height=720,fps60=1,smooth_edges=1"
pwsh port/ps3/dev/pruebas/probar.ps1 -Build ultima -Label mi720 -Set "scene_height=720,fps60=1,smooth_edges=1"
python port/ps3/dev/pruebas/comparar.py base720 mi720
python port/ps3/dev/pruebas/hoja.py mi720
python port/ps3/dev/pruebas/registro.py port/build/pruebas/registro_prueba9.txt
```

- Docker, RPCS3 y `git commit` no funcionan dentro del encierro (sandbox): pide permiso de una vez para correr esas órdenes afuera, y espera a que
  terminen antes de cerrar tu turno.
- `base` es la versión que el dueño tiene hoy en la consola. No la sobrescribas.
- `-Set` acepta cualquier ajuste del juego. Útiles: `test_capture_every=20,test_capture_from=200` (capturas), `test_exit_after=N`,
  `test_bench=60` (pelea en dividida), `rsx_low=0`. Los demás están en `docs/ps3/render3d.md`.
- Otras pruebas: `port/tests/ps3shaders/check.py` (sombreadores contra el rasterizador), `port/tests/ps3fight/run.sh`,
  `port/tests/ps3interp/run.sh` (imagen intermedia) y `port/tests/ps3video/run.sh` (ritmo de las imágenes). Usan la imagen `bt3-test-be`.
- **RPCS3 no predice tiempos de la consola.** Sirve para comparar imágenes y contar dibujos. Di siempre qué es medido y qué es supuesto.

## Reglas que ya costaron caras

1. **Memoria de video:** una escritura de 8 bytes (`std`, `stfd`) en una dirección que solo es múltiplo de 4 cuelga la consola, y RPCS3 no lo
   muestra. No quites `-mstrict-align` de `gs_rsx2d`, `gs_rsx3d`, `ps3video` ni `ps3panel`, y pónselo a todo archivo nuevo que escriba ahí.
2. **El procesador no debe leer memoria de video:** es lentísimo.
3. **`src/` y `gs_core.c` son comunes con el PC:** todo cambio va bajo `PORT_PS3`, y el PC queda igual.
4. La PS3 es big-endian y los datos del disco son little-endian.
5. Una pelea avanza a 30 pasos por segundo. `fps60` agrega una imagen intermedia repitiendo las órdenes del chip con las matrices a medio camino:
   lo que agregues al dibujo de un paso tiene que servir también para ella.
6. Todo cambio de imagen lleva un ajuste para apagarlo, así el dueño puede comparar en su consola.

## Cómo se trabaja

- El cambio más chico que resuelva la tarea, con el estilo del archivo. Sin opciones ni abstracciones que nadie pidió.
- Un commit por tarea terminada y probada, en inglés y empezando con `PS3: `, como los anteriores. **Sin líneas de atribución** (nada de
  `Co-Authored-By` ni «Generated with») y con el autor que ya está configurado en git.
- Solo la rama `ps3/codex`. Sin `push`, sin PR, sin reescribir historial, sin `git stash` ni `git reset --hard`.
- No agregues `.recomp.json`: ya está en `main`.
- **Nada del juego entra a git:** ni archivos del disco, ni capturas, ni EBOOT. Todo eso queda en `port/build/`, que git ignora.
- No escribas en `F:` (el pendrive), salvo lo dicho arriba, ni en la PS3. En `E:\Emuladores\RPCS3` solo lo que hace `probar.ps1`.
- No cierres programas que no abriste. No borres archivos que no creaste.
- Si algo falla dos veces por la misma causa, déjalo anotado en la lista con lo que viste y sigue con la tarea siguiente.
