# Tareas de Codex

En orden. Una a la vez, con las reglas de `AGENTS.md`. Al terminar una, cambia su estado y escribe debajo el commit, lo medido, lo supuesto y lo que
no se probó. Las pruebas 9 y 10 en la consola están en [rendimiento.md](rendimiento.md).

**Dónde estamos, en dividida con bordes suaves y `fps60=1`:** la prueba 11 dio 50,8–51,4 imágenes por segundo a 960×720 y 41,3 a 1280×720.
En la prueba 10, 448 líneas fijas dieron 59,9 imágenes por segundo y 576 dieron 56,5.

## 1. Texturas del luchador al recibir golpes — HECHA (`ps3_ppu`)

Al golpear seguido al rival siempre bajan los fps (lo vio el dueño). A 448, donde el chip va sobrado, 11 de los 21 pasos lentos rehacen texturas:
hasta 12,7 ms por paso y varios seguidos. Sospecha: el destello cambia la paleta, y la textura anterior se recicla a los 2 cuadros
(`port/ps3/gs_rsx3d.c`, `sFrames - t->last >= 2` en la búsqueda de texturas), así que al golpe siguiente se hace otra vez.

- Guardarlas más tiempo (unos 30 cuadros), sin agotar la reserva: si no hay lugar, se recicla la más vieja como hasta ahora.
- El registro no dice cuándo hay golpes: anotar por tramo cuántas texturas se rehicieron, cuántas ya se habían hecho hace poco, y su peor paso.
- **Hecho cuando:** en una pelea con golpes seguidos se rehacen claramente menos texturas, la imagen es idéntica y no aparece «thrown out».

**Commit `PS3: Keep recently used texture variants`.** La caché guarda las variantes durante 30 pasos si hay espacio.
`rsx_tex_keep=0` recupera la política anterior. El registro por tramo cuenta reconstrucciones, repeticiones, tiempo del peor paso,
expulsiones y faltas de espacio. Compilación y revisión aprobadas.

- **Medido en RPCS3**, a 448 líneas con `fps60=1` y bordes suaves. En la pelea dividida, de 1.562 a 418 reconstrucciones (-73 %)
  y de 855 a 0 repeticiones detectadas en menos de 30 pasos. En la primera racha de cuatro golpes, de 315 a 109 reconstrucciones
  en 60 pasos. El peor paso de texturas de la dividida pasó de 2.443 a 1.963 µs. Cero expulsiones, cero «thrown out» y cero faltas de espacio.
- **Imagen.** `comparar.py` dio 203 de 203 pares idénticos. Coincidieron los 585 BMP completos, incluidas las intermedias,
  tanto entre `t1off3` y `t1on` como entre `t1base` y `t1on`. Capturas y registros en `port/build/pruebas/runs/`.
- **Por confirmar.** El destello sigue siendo una hipótesis. Falta probar a 720 líneas y medir el efecto en la PS3 Slim.

## 2. Automática baja de 576 a 448 sin motivo — HECHA (`ps3_ppu`)

Al subir a 576, el propio cambio provoca un paso lento; el juego cree que 576 no cabe y vuelve a 448 en menos de medio segundo (en el registro,
segundos 305,6 a 305,9 y 333,05 a 333,30). 576 pide de media unos 26 ms de los 30 que caben. Buscar «tamano automatico» en `ps3diag.c` y quién lo llama.

- No contar los primeros pasos después de un cambio, y no bajar por un solo paso malo.
- Sí bajar rápido si el chip de verdad no da: la fluidez va primero.
- **Hecho cuando:** repasando los tiempos del registro, los cambios inútiles desaparecen y los tramos realmente pesados siguen bajando.

**Commit `PS3: Stabilize automatic scene sizing`.** Automática usa el tiempo del paso que acaba de terminar. Descarta nueve medidas al subir
y cinco al bajar. Después baja si tres de las últimas cuatro pasan de 30 ms. Limpia el historial al cambiar de tamaño o volver de un tamaño fijo.
`rsx_auto_stable=0` recupera el comportamiento anterior.

- **Registro 9.** Las reconstrucciones parciales desde 305,593 y 333,050 s quedaron en 576 con la política nueva y volvieron a 448 con la anterior.
  El registro guarda solo algunas muestras. Los valores intermedios se completaron para la prueba. Con el tamaño ya asentado, una muestra de
  65,808 ms por sí sola mantuvo 576, y una carga sostenida provocó la bajada al tercer paso lento. La secuencia de 37/37/26/37 ms también bajó.
- **RPCS3.** Compilación y `ps3video` aprobados. A 576 líneas fijas con `fps60=1` y bordes suaves, los 173 BMP coincidieron con la base
  en las peleas entera y dividida (`comparar.py`: 61/61 pares). En automática, con el tiempo emulado dividido por cuatro (`test_chip_part=4`),
  el registro mostró 448 → 576 → 720 y cero expulsiones de texturas. Capturas en `port/build/pruebas/runs/t2final` y `t2autocierre`.
- **Por confirmar en la PS3 Slim.** Cuánto duran las subidas a 576 y cuándo baja con carga real. La bajada se comprobó con las pruebas dirigidas.

## 2b. Leer los registros nuevos de la consola — HECHA (`ps3_ppu`)

El dueño probó el commit 53cdbf0 (tareas 1 y 2) en su PS3. Los registros están copiados en `port/build/pruebas/consola10/` y también en
`F:\BT3_REGISTRO` (solo lectura). Los `registro_001` a `005` son de pruebas anteriores; el 005 es la prueba 9. Los de número mayor son los nuevos.

- Usa `registro.py` y las líneas «texturas RSX» y «tamano automatico». Compara con la prueba 9 en Automática, 576 y 720, en dividida.
- Responde: ¿bajaron las texturas rehechas y sus pasos lentos?, ¿Automática aguanta más en 576 sin perder fps?, ¿algún error o caída nueva?
- Escribe la prueba 10 en `rendimiento.md` y corrige las tareas siguientes si los datos cambian la prioridad. No toques ni mezcles en el commit los
  cambios sin commit de la tarea 3.
- Si no hay un registro nuevo, márcala TRABADA y dilo.

**Commit `PS3: Document the tenth console test`.** La [prueba 10](rendimiento.md#prueba-10-25-de-diciembre-pantalla-dividida-60-y-bordes-suaves)
compara los registros 006 y 007 con el 005.

- **Medido en PS3 Slim.** En dividida bajó el tiempo medio de texturas en los tres modos. La prueba 9 carece del contador de reconstrucciones, así que
  el descenso de su cantidad sigue sin medirse. A 576 líneas fijas subió de 55,0 a 56,5 fps y a 720 quedó en 33,2 fps.
- **Automática.** La vuelta más rápida de 576 a 448 pasó de 0,25 a 0,52 s. En la primera pelea comparable, la proporción de pasos a 576 pasó del 22 %
  al 16 % y las dos pruebas rondaron los 60 fps. Falta repetir la misma pelea con las mismas acciones para medir el efecto del ajuste.
- **Errores.** El 006 se quedó pegado en el menú a 720. El 007 cerró normalmente. Hubo expulsiones de texturas, con cero fallos de espacio en esa caché.
  La causa del cuelgue sigue abierta. La escena de 960×720 mantiene la prioridad por el límite del chip a 720.
- **Verificación.** Se volvió a correr `registro.py` en los tres registros y se recalcularon los tramos de dividida. Esta lectura no incluyó
  pruebas de imagen ni una nueva ejecución del juego.

## 3. Escena de 960×720 — HECHA (`ps3_render`)

Es lo que más acerca a la meta: un 25 % menos de píxeles que 1280×720. La pelea se dibuja a 960×720 y se estira a lo ancho; el HUD sigue a 1280×720.

- Elegible en el panel y con un ajuste; 1280×720 sigue disponible. Los tamaños están en `sSizeOff`, `BIG_*` y `MID_*` de `gs_rsx3d.c`.
- Revisar proporciones del HUD, línea de la pantalla dividida, contorno, bordes suaves, humo chico (`rsx_low`), fundidos (AT_SNAP) e imagen intermedia.
- **Hecho cuando:** menús, pelea entera y dividida se ven bien, y con 1280×720 la imagen es idéntica a la de antes.
- Ahorro supuesto: 6-8 ms por par de imágenes.

**Commit `PS3: Add a 960x720 scene mode`.** En el panel L3+R3, «Resolución de la escena» permite elegir 960×720.
Por archivo se activa con `scene_height=720,scene_width=960`. La escena tiene 25 % menos píxeles y se amplía antes de dibujar el HUD a
1280×720. `scene_width=1280` recupera el ancho completo. El registro distingue los dos modos.

- **RPCS3 a 960×720.** El menú principal se vio completo. Las peleas entera y dividida terminaron con `fps60=1` y bordes suaves.
  Se revisaron el HUD a 1280×720, la divisoria, el contorno, el humo, las ternas con imagen intermedia y el fundido de introducción (BMP 044).
  Se completaron corridas con `rsx_low` activado y desactivado. Quedó sin confirmar en qué cuadros se usó el pase de humo chico.
  Capturas en `port/build/pruebas/runs/t3v960`, `t3v960sinlow` y `t3v960menuauto`.
- **RPCS3 a 1280×720.** En una primera corrida se desfasaron las capturas. En la repetición, `comparar.py` dio 61/61 pares idénticos y
  los 173 BMP completos coincidieron byte por byte, incluidas las intermedias (`t3vbase1280b` y `t3vactual1280b`).
- **Verificación.** Pasaron la compilación, `check.py`, `pad_test` en big-endian y la revisión estática. `pad_test` comprobó la elección y
  el guardado de ambos tamaños. Quedó pendiente ver el panel abierto en RPCS3.
- **Por medir en PS3 Slim.** El ahorro de 6–8 ms por par sigue siendo una estimación. Falta un registro de consola para conocer el ahorro real
  y los fps en dividida a 720 líneas con bordes suaves.

## 4. Contorno y bordes suaves en una sola pasada — HECHA (`ps3_render`)

Hoy son dos pasadas a pantalla completa (`edge` y `smooth`): 1,8 ms más parte de los 3,3 de la salida, por imagen a 720.

- Juntarlas, o ahorrar una copia o lectura completa entre las dos. Si no se gana, dejarlo escrito y no forzarlo.
- **Hecho cuando:** una pasada menos por imagen, `check.py` bien y diferencias que no se noten a simple vista.
- Ahorro supuesto: 2-3 ms por par.

**Commit `PS3: Combine outline and object glow mask`.** El contorno calcula también la máscara del brillo y ahorra una pasada de escena
cuando ambos dibujos se pueden juntar. El suavizado sigue al final, después del brillo y el humo. `rsx_edge_glow=0` recupera las dos pasadas
para comparar. Pasaron la compilación, `check.py` y la revisión del cambio.

- **Medido en RPCS3.** En dividida, a 1280×720 hubo 147 fusiones en 147 pasos. El registro cuenta la pasada ahorrada en «niebla».
  Esa categoría bajó de 2.764 a 1.843 mil píxeles por imagen a 1280×720 y de 2.073 a 1.382 mil a 960×720. Las copias quedaron en 688 mil.
- **Imagen.** Con `fps60=1` y `smooth_edges=1`, las comparaciones con el cambio activado y desactivado dieron 61/61 pares y
  173/173 BMP idénticos por tamaño, incluidas las intermedias en pelea entera y dividida. A 1280×720, la opción apagada también
  coincidió con la base guardada. A 960×720 se repitió la prueba por un desfase entre corridas y un cambio de pose en la pantalla de carga
  que también apareció entre dos corridas activadas. Capturas en `port/build/pruebas/runs/t4final*`.
- **Por probar.** Faltó humo suficiente para evaluarlo por separado. El ahorro de 2–3 ms por par sigue siendo una estimación.
  Falta medir el tiempo y los fps en la PS3 Slim.

## 4b. Cuelgue en el menú de la consola — HECHA (`ps3_ppu`)

`port/build/pruebas/consola10/registro_006.txt`: a 720, el refresco deja de avanzar y el juego no se recupera. Buscar qué se dibujaba o cargaba en ese
momento, compararlo con las paradas de `registro_001` y `registro_003`, y revisar escrituras mal alineadas en memoria de video y esperas sin salida.
Arreglar solo si la causa queda demostrada. Si no, dejar en el registro lo que falta para encontrarla la próxima vez.

**Commit `PS3: Record menu stall diagnostics`.** A los 8 y 16 s sin avance, el registro muestra si el juego espera al dibujante,
si hay una lectura o apertura directa en curso y cuántas veces el juego esperó al cargador desde el último avance observado.
También guarda la etapa de foto o de video, el estado del cambio de imagen y las referencias del RSX.

- **Medido en PS3 Slim.** En `006`, a 720 líneas, se detuvo el refresco 3792 con `00782.bin` como último archivo. La foto
  guardada justo antes de salir muestra el selector de escenario en Wasteland - Noon. `001` y `003` se detuvieron en el título,
  a 448 líneas, tras cargar `00477.bin`. En los tres, los punteros de órdenes del RSX coincidían y siguieron iguales entre las
  muestras. El `006` registró un cierre normal después de la parada.
- **Diagnóstico.** La revisión de esperas y escrituras en memoria de video dejó la causa abierta. Que la foto se haya guardado
  al salir permite investigar sus etapas, pero falta saber si la parada ocurrió ahí. El próximo registro puede distinguir esas
  etapas de una espera al dibujante, al cargador o al RSX.
- **Pruebas.** Pasaron la compilación y los 21 casos de `ps3video`. En RPCS3 a 720, con 60 fps y bordes suaves, terminaron las
  peleas entera y dividida. `comparar.py` dio 66/70 pares idénticos con la base. Los cuatro distintos mostraron una pose distinta
  en la carga. En la repetición de la misma compilación también hubo diferencias al pasar de una escena a otra. El ajuste de
  revisión se recompiló y completó ambas peleas con 192 BMP y la misma diferencia de pose (66/70 pares idénticos con `t4b720b`).
  Las pruebas de menú llegaron al título y al video de introducción. Capturas y registros en `port/build/pruebas/runs/t4b*`.
- **Por verificar.** El menú interactivo y la salida nueva del vigilante quedaron pendientes en RPCS3. Para ubicar la causa
  falta un registro de otra parada en la PS3 Slim.

## 5. Brillo y desenfoque compartidos entre las dos imágenes — HECHA (`ps3_render`)

La imagen intermedia repite todas las órdenes del paso, también las páginas chicas del brillo y del desenfoque. Reutilizar las del paso.

- Ojo con el orden: qué imagen se dibuja primero y qué superficie se pisa.
- **Hecho cuando:** la intermedia no repite esas páginas y `ps3interp` sigue bien.
- Ahorro supuesto: 1-2 ms por par.

**Commit `PS3: Share glow and blur work pages between pictures`.** La intermedia reutiliza las páginas ya dibujadas y aplica los efectos
sobre su escena. `rsx_share_fx=0` recupera el dibujo anterior. Compilación, `ps3interp`, prueba de sombreadores y revisión aprobadas.

- **Medido en RPCS3.** Dos peleas, incluida la dividida, a 1280×720, con `fps60=1` y bordes suaves. En un tramo de la dividida el registro
  contó 4.454 pasadas de brillo y 262 de desenfoque compartidas. Con el ajuste apagado contó cero. Las 173 capturas de la base coincidieron
  con el ajuste apagado. Dos corridas activadas coincidieron en las 173 capturas. En `comparar.py`, activado frente a apagado dio 10 de 61
  pares idénticos y 34 con menos de 0,05 % de píxeles distintos. El peor par difirió en 0,552 %. En la imagen del paso, la diferencia visible
  del borde inferior corresponde a que el desenfoque por distancia queda limitado a las 224 filas que escribió y desaparece una franja oscura.
  Las intermedias también cambian por usar el brillo y desenfoque del paso. Capturas y registros en `port/build/pruebas/runs/t5{base2,off3,on3,on4}`.
- **Medido en `ps3fight`.** 118 intermedias con cada ajuste y cero errores en las órdenes del chip. Se saltaron 4.425 pasadas con el ajuste
  activo y cero con el ajuste apagado. Registros en `port/build/pruebas/t5fifo-{on,off}`. Para correr la prueba se usó una copia temporal del
  lanzador que solo enlazó los datos y objetos necesarios, porque el lanzador habitual copiaba también las capturas.
- **Por medir.** El ahorro de 1-2 ms por par sigue siendo una estimación. Falta medirlo en la PS3 Slim y comprobar ahí si sostiene los 60 fps.

## 4c. ¿El cuelgue del menú lo provoca la foto? — TRABADA (`ps3_ppu`)

Dato nuevo del dueño: en esa partida sacó una foto **sin querer**, en la selección de personaje, y el juego se le colgó. No aclaró cuánto pasó
entre una cosa y la otra. En `registro_006` la parada se anota a los 80,6 s (8 s sin avance) y la línea `foto 1` recién sale a los 102,8 s, al
cerrar. Sospecha, sin demostrar: la foto se pidió antes de la parada y quedó a medias.
Después aclaró que cree que se colgó **de la nada** y que la foto salió de pasada: puede ser consecuencia y no causa. No des nada por hecho.

- Revisar todo el camino de la foto (botón, copia de la imagen, escritura al disco) y sus esperas, a 720 y con `fps60=1`.
- Probar en RPCS3 fotos en menús y seguidas. Que ahí no falle no descarta la consola.
- **Hecho cuando:** la causa está demostrada y arreglada, o el camino de la foto quedó descartado con razones anotadas aquí.

- **Medido en la PS3 Slim.** En `006`, el montón C marcó 13.869 KiB a los 68,435 s, antes de la parada, y 17.473 KiB a los
  89,113 s, durante la parada. Al salir volvió a 13.869 KiB. La diferencia de 3.604 KiB es compatible con la copia de 3.600 KiB
  que usa una foto de 1280×720.
  El BMP tiene el tamaño esperado y se anotó a los 102,839 s, 17 ms antes de que el juego registrara la solicitud de salida.
  En `001` y `003`, detenidos en el título a 448 líneas, el montón quedó estable y no se registraron fotos guardadas.
- **Revisión.** Con el panel abierto, △ pide una foto. El hilo de dibujo la guarda antes de presentar la imagen. El RSX copia
  la imagen en cuatro tandas a memoria principal y el hilo espera una referencia por tanda, sin límite de tiempo. Luego busca
  un nombre libre y escribe el BMP en el mismo hilo. En el último tramo de menú de `006` no hubo imágenes intermedias pese a
  `fps60=1`. Los punteros iguales del RSX indican que consumió las órdenes publicadas cuando se tomó la muestra.
- **Pruebas.** Pasó la compilación. En RPCS3, con 720 líneas, `fps60=1` y bordes suaves, se guardaron cinco fotos durante el
  arranque y, en otra pasada, cuatro seguidas en el menú Versus. Las cuatro son BMP de 1280×720. Después de la última, el menú
  siguió dibujando hasta el cierre programado a las 3.500 presentaciones. La pasada de menú omitió los logos y el video inicial.
  No se probó el selector de personajes. Fotos y registros en `port/build/pruebas/runs/t4cfotos` y `t4cfotos4`.
- **Motivo.** El montón apunta a que había una foto en curso durante la parada. Falta saber si la primera detención coincidió
  con la foto y en qué etapa. Para resolverlo hace falta un registro de la Slim con el diagnóstico de 4b, que distingue la
  copia, la espera de referencia y la escritura del BMP. La revisión dejó el código del juego tal cual.

## 6. Qué son los efectos que cuestan 5-8 ms — HECHA (`ps3_render`)

La parte más cara de cada imagen a 720. Contar por dibujo píxeles y mezcla en una pelea con humo, auras y ráfagas, y anotar los cinco más caros en
`rendimiento.md`. Solo después, proponer. No cambiar código todavía.

**Commit `PS3: Document the cost of split-screen effects`.** El [desglose de efectos](rendimiento.md#efectos-a-1280720-en-dividida-tarea-6)
ordena los cinco dibujos de mayor cobertura y explica sus mezclas. La propuesta es probar si conviene reservar una pasada de
efectos a tamaño reducido para la vista derecha.

- **Banco de pruebas.** A 1280×720 en dividida se contaron 54.659 dibujos en 685 imágenes principales. Los cinco picos quedaron en
  la vista derecha, con hasta 5,48 millones de píxeles contando capas superpuestas. Las dos mezclas de brillo y la de desenfoque
  sumaron el 37,1 % de la cobertura con mezcla de la pelea.
- **Pruebas.** Pasó la compilación. En RPCS3, con `test_bench=240`, 720 líneas, `fps60=1` y bordes suaves, la captura 225 de
  `t6vercorto` muestra polvo, un aura y una ráfaga en dividida. Contra `t6verbase` hubo 17 de 90 pares idénticos y 60 con menos de
  0,05 % de píxeles distintos. El peor par difirió en 0,550 %, con una franja inferior como la documentada en la tarea 5.
  Las acciones de QEMU y RPCS3 difieren, así que las capturas sirven para verificar los efectos visibles de la prueba.
- **PS3 Slim.** El registro de la prueba 9 midió 5,3–7,7 ms por imagen para el bloque entero «efectos y 2D». Falta medir el tiempo
  de cada dibujo y comprobar el ahorro de la propuesta en la consola.

## 7. Estados que se recalculan sin cambiar — HECHA (`ps3_ppu`)

`state_get` en `gs_rsx3d.c`: cientos de veces por paso, 1,4-2,0 ms. Reutilizar el anterior cuando sus entradas no cambian. Ahorro supuesto: 1 ms.

**Commit `PS3: Reuse unchanged draw states`.** La caché distingue mejor los estados de ambas vistas y reutiliza descartes
repetidos, conservando la invalidación de las páginas de trabajo. `rsx_state_reuse=0` permite volver al cálculo anterior.

- **RPCS3.** Compilación sin errores. A 720 líneas, con `fps60=1` y bordes suaves, las 173 capturas de `t7off1800` y
  `t7on1800` coincidieron píxel por píxel al emparejarlas por número de captura. En dos tramos de pelea dividida, los estados
  calculados por paso bajaron de 721 a 660 y de 685 a 620. Los límites de los tramos difirieron entre corridas. Hubo imagen
  intermedia en todos los pasos de esos dos tramos y cero expulsiones de texturas.
- **Revisión.** Sin hallazgos que bloqueen el cambio. Falta medir el ahorro de tiempo y los fps en la PS3 Slim.

## 8. Leer el registro 008 de la Slim — HECHA

La [prueba 11](rendimiento.md#prueba-11-26-de-diciembre-960720-y-1280720-en-dividida) deja los resultados del registro nuevo del pendrive.
En dividida con bordes suaves y `fps60=1`, hubo 41,3 fps a 1280×720 y 50,8–51,4 fps a 960×720.
Se corrió `registro.py` y se comprobó con SHA-256 la copia local ignorada por git en `port/build/pruebas/consola11/`. Esta tarea fue de lectura y documentación.

## 9. Texto de copyright recortado al arrancar — HECHA (`ps3_render`)

El dueño vio letras medio cortadas antes de que salga Goku. Reproducir el arranque completo a 720p y corregir el dibujo del aviso.
Comparar capturas del aviso con el ajuste encendido y apagado, dejando una referencia del título que viene después.

**Commit `PS3: Fix seams in tiled startup artwork`.** El filtro respeta las coordenadas completas de las piezas que forman
el aviso y algunos fondos. `rsx_picture_tiles=0` recupera el muestreo anterior. La primera prueba mostró que una condición de
ancho excluía al aviso en pantalla ancha. Se quitó esa condición y se recompiló.

- **RPCS3.** A 1280×720 y 960×720 se ve completa la línea que cruza la unión horizontal. Se revisaron el título y el menú principal.
  Con 22 capturas por tamaño, las dos corridas finales cerraron normalmente. Comparación en `t9aviso1280final` y `t9aviso960final`
  frente a `t9aviso1280off` y `t9aviso960off` en `port/build/pruebas/runs/`. Compilación y revisión aprobadas. Falta verlo en la Slim.

## 10. Reducir el costo de los efectos a 960×720 y 1280×720 — HECHA (`ps3_render`)

Probar la [reserva de una pasada reducida para la vista derecha](rendimiento.md#efectos-a-1280720-en-dividida-tarea-6) u otro ahorro que
indique la medición. Comparar carga de mezcla y capturas con humo, auras y ráfagas en las dos vistas, incluidas las imágenes intermedias,
con `fps60=1` y `smooth_edges=1`. Si la imagen cambia, dejar un ajuste para comparar. Medir los fps finales con otro registro de la Slim.

**Commit `PS3: Add an optional reduced pass for right-view effects`.** `rsx_low_right=1` permite una pasada extra para efectos
grandes de la derecha después de gastar las dos normales. El ajuste queda apagado por defecto. Compilación y revisión aprobadas.

- **Banco de pruebas.** En 685 imágenes de dividida hubo 99 pasadas extra por tamaño. La cobertura estimada de «efectos y 2D»,
  contando el borrado extra, bajó 2,93 % a 1280×720 y 1,96 % a 960×720. [Desglose](rendimiento.md#pasada-reducida-extra-a-la-derecha-tarea-10).
- **RPCS3.** Terminaron ambas peleas con intermedias y bordes suaves. Coincidieron los 90 pares de `comparar.py` por tamaño.
  En esas peleas la pasada extra no se activó. Los registros y las capturas están en `port/build/pruebas/runs/t10fx*`.

## 10b. Medir la pasada extra activa en la Slim — REEMPLAZADA por la tarea 23

Falta un registro de la consola con `rsx_low_right=1` y efectos grandes en dividida. Comparar contra `rsx_low_right=0` en la misma
pelea, a ambos tamaños, y confirmar que el contador de pasadas extra sea mayor que cero. Revisar el humo y las luces con la pasada activa.

## 11. Modo opcional 1920×1080 — HECHA (`ps3_render`)

La salida HDMI ya se puede pedir con `video_mode=2`. La escena 3D hoy tiene tope de 1280×720. Verificar la salida existente y evaluar
una escena 1920×1080 elegible si cabe en memoria de video. Priorizar que arranque y se vea bien en menús y combates, con 30 fps como
modo de prueba y sin exigir 60 fps. Comprobar el retorno a 720p y registrar el tamaño real de la salida y de la escena por separado.

- **Salida existente verificada en RPCS3.** Con `video_mode=2`, `scene_height=720` y `fps60=0`, el arranque y el menú llegaron a
  la presentación 660. La salida fue 1920×1080 y las capturas de la escena, 1280×720. El emulador rechazó los mosaicos de salida
  con filas de 7680 bytes. El juego siguió sin ellos. Registro en `port/build/pruebas/runs/t11salida1080/bootlog.txt`.

**Commit `PS3: Add an optional native 1080p scene mode`.** `video_mode=2` pide salida 1080p. `scene_height=1080` o el panel eligen
la escena nativa si hay salida panorámica y 36 MiB extra de memoria de video. Las superficies de 1920 usan filas lineales.
Automática conserva el tope de 720 líneas. Si no hay modo nativo disponible, se intenta a 720 líneas.

- **RPCS3.** El aviso, el título y el menú se vieron a 1920×1080. Terminaron las peleas entera y dividida con `fps60=0` y bordes suaves.
  El registro distingue escena y salida. Con `video_mode=1` y `scene_height=1080`, el juego volvió a 1280×720.
- **Capturas.** El aviso y el menú admitían la copia completa, pero en combate no cabía en el montón C. Guardar por franjas de hasta
  1 MiB recuperó 56 BMP a 1920×1080 de la prueba de peleas. Los 11 BMP de menú a 1080 y los 11 de vuelta a 720 coincidieron byte por
  byte con la captura anterior. Registros y capturas en `port/build/pruebas/runs/t11franjas*`.
- **Verificación.** Pasaron la compilación, `pad_test` en big-endian, los 21 casos de `ps3video` y la revisión. Falta probar en la PS3 Slim
  el arranque, el modo 1080 y los fps de combate. El emulador solo comprueba el dibujo.

## 12. Integrar el port en `main` — HECHA

El merge `c8525eb` incorporó `ps3/codex`, que ya contenía todo `ps3/build-docker`. El código del port coincide con el de
`ps3/codex` y `main` conserva el `.recomp.json` que ya tenía. Las reglas, el agente revisor y el lanzador ahora usan `main`.

La compilación en Docker y el arranque a 720p en RPCS3 pasaron desde `main`. En `main-integrada-720`, 10 de 11 capturas
coincidieron con `t11franjas-vuelta720`. La restante mostró una boca animada en una posición distinta en el menú. El lanzador
aceptó `main` y cerró al comprobar que no quedaban tareas pendientes.

## 13. Leer registros y foto de la prueba 12 — HECHA

Se verificó la copia de `registro_009.txt`, `registro_010.txt`, `registro_011.txt` y `foto_02.bmp` en `port/build/pruebas/consola12/`.
El 009 es de la compilación anterior. El 010 y el 011 son de la compilación de `main` del 26 de diciembre a las 22:19:22 que se
copió al USB. Los resultados se anotaron en [rendimiento.md](rendimiento.md#prueba-12-registros-009-a-011-de-la-slim).

## 14. Evitar que guardar fotos congele la partida — HECHA (`ps3_ppu`)

El registro 011 confirma que el juego esperaba al hilo de dibujo durante «escribir BMP». Guardar y buscar el nombre fuera de ese hilo.
Probar fotos seguidas, escritura lenta, cierre y vuelta al juego en RPCS3. Queda por confirmar en la Slim.

**Commit `PS3: Save panel photos off the draw thread`.** El RSX copia la imagen a memoria principal y un hilo separado busca
el nombre y guarda el BMP. Solo se acepta una foto a la vez. El juego no espera a que se guarde al salir. La revisión añadió el
vaciado de avisos de foto al cerrar.

- **RPCS3.** Con nueve segundos de espera simulada en el escritor, se guardaron BMP válidos de 1280×720 y 1920×1080 y el menú
  siguió avanzando. Las solicitudes repetidas con una foto en curso quedaron registradas. A 1080p alcanzó el cierre programado a
  las 2.300 presentaciones. Registros en `t14foto-lenta720` y `t14foto-lenta1080`. Pasaron los 21 casos de `ps3video`.
- **Pelea en RPCS3.** Con la misma demora se guardó `foto_15.bmp` de 1280×720 en `t17-ki960-v2`. Terminaron ambas peleas.
  Falta confirmar la escritura con el USB real de la Slim.

## 15. Elegir 1920×1080 desde el panel al arrancar a 720p — HECHA (`ps3_ppu`)

Mostrar la opción también con la salida a 720p y guardar los ajustes necesarios desde el panel. Indicar si hay que reiniciar el juego.
Si la consola rechaza 1080p, dejar operativa la salida previa y explicar qué pasó. Probar la selección y la vuelta a 720p.

**Commit `PS3: Offer native 1080p from the resolution panel`.** En la salida de 720p, el panel guarda el modo de vídeo y la
escena de 1080p y pide cerrar el panel y reiniciar el juego. Se puede cancelar antes de reiniciar. Con la salida 1080p activa,
elegir una escena menor la cambia al tiro. Si se rechaza 1080p, el panel muestra el motivo y permite volver a 720p.

- **RPCS3.** `t15-panel720` guardó `video_mode=2`, `scene_width=1920` y `scene_height=1080` con salida 1280×720 hasta cerrar.
  `t15-reinicio1080` arrancó con esos valores y mostró el menú a 1920×1080. Falta confirmarlo en la Slim.
- **Pruebas.** Pasó `pad_test` con la selección, cancelación y fallback. La revisión detectó que la consola podía aceptar una
  petición que no llegaba a confirmar. Se agregó el respaldo y una prueba de `ps3video`. Pasaron los 22 casos en QEMU.

## 16. Revisar el fondo recortado del ataque definitivo — HECHA en RPCS3 (`ps3_render`)

En `port/build/pruebas/consola12/foto_02.bmp`, el fondo de Goku termina cerca de x=1190 y deja visible el escenario a la derecha.
El registro identifica a Gohan adolescente Super Saiyajin 2 (16), Piccolo (22) y el escenario 6, en pantalla dividida.
Repetir el ataque y revisar la posición de la capa a 960×720, 1280×720 y con la misma escena sin pausa. Corregir si se reproduce un recorte
del port y comprobar que el arreglo no cambia los demás efectos.

- **Causa.** Es el modelo del fondo del ataque: con la imagen en 16:9 llega a x=476 de las 512 de la escena. `chain_block` reconoce ese modelo por
  su contenido y corre su borde derecho hasta pasar el de la pantalla. `rsx_gohan_bg=0` lo deja como estaba.
- **Comprobado.** A 1280×720, el mismo ataque con y sin el arreglo: de unas 190 capturas cambian 6, las de ese fondo, y solo donde faltaba.
  `test_bench_ultimate=1` repite la pelea.
- **960×720.** El fondo también llega al borde. La imagen chica de la esquina que salía en `t16-definitivo960` no aparece en la compilación de la tarea 19.
- **Falta.** Verlo en la Slim.

## 17. Medir la bajada de fps al cargar ki con L2 — HECHA en RPCS3 (`ps3_ppu`)

Medido en `rendimiento.md`, «Comparación con L2». Es el costo de las capas grandes del aura, más que el de sus dibujos, y en la consola lo empeoraba
la pausa de intermedias. Lo atienden las tareas 19 y 20; falta el registro de la Slim.

## 19. Recortar el par de imágenes en dividida — HECHA en RPCS3, sin medir en la consola

(La 18 es el medidor, más abajo.) A 1280×720 el par costaba unos 38 a 40 ms de chip (estimado del registro 011: 20 ms por
imagen) y tiene que quedar bajo 33,3. Cinco ajustes, todos encendidos y descritos en `render3d.md`: `rsx_fast_smooth`, `rsx_fast_edge`,
`rsx_share_low`, `rsx_one_scale` y `rsx_skip_z`.

- **Comprobado.** `check.py`: el contorno nuevo da lo mismo (0,06 de 255) y el suavizado queda a 0,7 de 255 de su fórmula. Pasan `ps3interp` y
  `ps3video`. En RPCS3, dividida con 60 y bordes, encendidos contra apagados: 17 pares por tamaño, con a lo más 1,1 % de píxeles
  distintos a 1280×720 y 3,3 % a 960×720, todos en bordes.
- **Lo que cambia.** En la intermedia, el humo tapa según la posición del luchador en el paso: hasta 13 % de píxeles distintos en esa
  imagen, con 2,5 % a más de 40 de 255. Si se nota en la consola, `rsx_share_low=0`.
- **Registro.** «efectos y 2D» se separa en humo reducido, brillo y desenfoque, y el resto.
- **Falta.** Medir cada ajuste en la Slim.

## 20. No perder segundos de intermedias por un golpe pesado — HECHA en la simulación, sin medir en la consola

En el registro 011, a 960×720, una pelea larga tuvo 570 intermedias en 588 pasos y otras dos, 108 en 597 y 34 en 576: unos pocos pasos
largos dejaban al juego sin intermedias de 0,25 a 4 s. Ahora el tiempo del chip en cada paso decide el siguiente: si el par pasó de 33,3 ms va
una sola, y vuelven dos cuando dos pasos seguidos indican que caben. Lo que cuesta el par respecto de una se aprende en el camino, y cada
120 pasos se prueba igual. La pausa por tiempo queda para lo que no es del chip.

- **Simulado (`port/tests/ps3video`).** Con un golpe pesado cada 2 s, 37,0 → 54,5 imágenes por segundo; cada segundo, 32,4 → 48,9. Si el par
  no cabe nunca, queda en 30 parejo. Los demás casos dan lo mismo.
- **Falta.** El registro de la Slim. Para comparar, `fps60_fit=0`.

## 18. Medidor — HECHA en RPCS3, sin usar en la consola (`ps3_ppu`)

Compara tamaños, intermedias y opciones del chip sobre una sola pelea en pausa. Anota las tres referencias, el costo por
imagen y por par y los ajustes que se restauraron. Comprobado en RPCS3 a 1280×720 y 960×720, en dividida: termina todos los casos, y la imagen de
antes y la de después son iguales byte por byte. Falta usarlo en la Slim.

## 21. Ancho automático a 720 líneas — HECHA en la simulación y en RPCS3, sin medir en la consola

Opción «720, ancho automático» del panel (`scene_height=720,scene_width=0`): 1280 mientras quepa, menos ancho cuando la escena se pone pesada.
«960 x 720» y «1280 x 720» siguen fijas. Descrito en `render3d.md`.

- **Simulado (`pad_test.c`).** Con 27 o 31 ms de chip se queda siempre en 1280. Con 38 ms baja una vez a 1040, con 4 pasos tarde de 900. Un tirón
  suelto no lo mueve. Si ni a 960 cabe, se queda ahí.
- **RPCS3.** Dividida, 60 y bordes, recorriendo cinco anchos cada 11 pasos contra 1280 fijo: 16 pares, a lo más 5,7 % de píxeles distintos; ninguna
  intermedia perdida. Dejándolo solo, bajó de 1280 a 960. No se vio volver a 1280 ahí: el chip de RPCS3 es demasiado lento.
- **Falta.** El registro de la Slim, que dirá cuánto rato aguanta a 1280.

## 22. Mejoras del port de PC — HECHAS las que caben, en RPCS3; sin probar en la consola

Trabajo en `ps3/mejoras` con `d446037` como referencia de `main`. El inventario y los costos de las opciones pendientes están en [MEJORAS-PC.md](MEJORAS-PC.md).

- **Técnicas (`977d8af`).** Contra Z y bombardeo usan la aritmética de la pelea y quedan apagadas hasta que se enciendan en el panel. El cambio rige desde la próxima pelea.
- **QEMU big-endian.** Pasan el panel y las pruebas de las dos técnicas con los objetos compilados para PS3. Los 124 ticks registrados con las técnicas apagadas coinciden con la referencia. Las dos peleas terminan también con ambas encendidas.
- **RPCS3.** Se tomaron 117 capturas de la referencia y 111 de la candidata. Las 46 que `comparar.py` emparejó sin desfase son idénticas. Al comparar todos los BMP, 109 de los 111 tienen una copia exacta en la referencia. Los otros dos corresponden a una presentación que el emulador capturó tres veces en la candidata y una en la referencia. En la segunda pelea también difiere la cantidad de repeticiones del tick 30. 
- **Barras, menús, brillo, sonido, juego y mandos.** Pestañas Imagen, Sonido, Juego y Mandos del panel. Sin tocar nada, las 111 imágenes distintas de dos
  peleas son iguales byte por byte a las de `main`. Vistas en RPCS3: las tres formas de las barras en una vista y en dividida, los menús anchos, 4:3
  y estirados, el brillo a 0, 100 y 200 %, y las seis pestañas. `pad_test.c` comprueba los valores, la zona muerta, el Cuadrado en choques y la vibración.
- **Sin comprobar.** Los volúmenes de oído, y un choque de poderes de verdad con Cuadrado. «Desbloquear todo» se probó hasta la confirmación.
- **Revisión.** El cambio de pestaña podía mezclar la pestaña nueva y la fila vieja en el hilo de dibujo. Ahora se publica la selección completa de una vez.
- **PS3 Slim.** Falta probar esta tarea y medir el rendimiento en la consola del dueño.

## 23. Rayos y auras a tamaño reducido — HECHA en RPCS3, sin medir en la consola

En la prueba 13 las imágenes caían a 30 al cargar o lanzar un rayo. Lo que oscurece la imagen entre dos capas de luz cerraba el lienzo
reducido, y con dos lienzos por imagen el resto de las luces se pintaba a tamaño completo (hasta unas 22 pantallas de 512×448).

- **Cambio (`rsx_low_more`, encendido).** A 720 hay hasta cinco lienzos por imagen. Los tres nuevos usan las superficies de 576 líneas, que a ese
  tamaño están libres: no pide memoria. Reemplaza a `rsx_low_right`, así que la tarea 10b ya no hace falta.
- **RPCS3.** Dividida a 1280×720, los dos cargando y lanzando rayos, contra el dibujo completo (`rsx_low=0`): 33 momentos comparados, 2,0 de 255 de
  diferencia media en el peor y menos de 1,3 en los demás. En las ocho pasadas extra anotadas, 23,0 millones de píxeles pasaron a 13,0 con copia, borrado y mezcla.
- **Medidor.** `scene_size` acepta cualquier ancho fijo desde 960. Antes el medidor se cortaba si partía con el ancho automático en 1200.
  En RPCS3 ya acepta 1200, pero esa pasada no terminó: faltaron informes del chip, como en otras a 1280 y 960.
- **Falta.** El registro de la Slim lanzando rayos. Para comparar, `rsx_low_more=0`.

## 24. Aliviar 1920×1080 — PENDIENTE, después de 720p a 60

**[consola]** Prueba 13, dividida sin intermedias: 65,0 ms de chip por paso y 14,9 imágenes por segundo. Son 2,25 veces los píxeles de 1280×720,
pero cuesta más que eso. A 1080 la escena, la profundidad y la pantalla usan filas lineales de 7680 bytes, sin mosaicos; a 448 los mosaicos bajaron la
imagen de 20,0 a 14,7 ms. **Supuesto:** con filas de 8192 bytes, que el chip sí acepta en mosaico, 1080 los recuperaría. Falta ver si cabe la memoria
(8192×1080 pasa los 8 MiB por superficie) y las zonas de mosaico libres.

## 25. Español desde el disco europeo — HECHA (28-dic), sin probar en la consola

`python port/tools/ps3_spanish.py <iso europea SLES-54945> <carpeta DATA>` hace `DATA/PZS3ES1.AFS` (59 MB, 83 archivos de menús, avisos de pelea e
historia). Si está, el juego abre esos en vez de los suyos (`plat_file.c`). Los nombres de las técnicas en español ya vienen en el disco de USA
(entrada 0x30 de cada luchador, `bobj_a.c`). Ajuste `spanish` y fila «Textos en español» del panel; cambia al abrir el juego de nuevo.

**Disco de USA ya traducido** (el de doblaje latino de 2016, «VL Final»). Se copian sus `BIN`, `DATA` y `SLUS_216.78` como los de USA.

- Sus menús ya son los del europeo y su historia es propia. En inglés le quedan `4,449,462,473,477,608,609`: se pasan como cuarto argumento, y el
  juego deja los nombres de técnica del disco. Los golpes normales y los títulos de esa lista siguen en inglés: así vienen.
- 825 archivos de luchador tienen textos más largos sin arreglar la tabla. El conversor los rechazaba y la pelea no cargaba. Ahora pasan los 3399
  (`le_check`), y los de USA salen iguales byte por byte. Donde el texto corrió los labios, esa boca queda quieta.
- Una de sus voces es de 44100 Hz y suena un 9 % más rápida.
- El doblaje latino va en las voces «Inglés» del juego (Opciones > Sonido > Voz); las japonesas siguen intactas. El registro anota cuál tiene la
  partida («opciones de la partida»).
- Sus 30 canciones pesan de 2,6 a 29 MB (las de USA, hasta 4,4) y se cargaban enteras: ver la tarea 27.

Medido solo en RPCS3: título, menús, pelea, pausa y lista de técnicas con los dos discos; intro e historia con el doblado.

## 26. Primer release: de la ISO de USA a un PKG — HECHA (28-dic); el PKG se instala y funciona en la consola

El release no trae nada del juego. `bt3-crear-pkg` (`port/setup/ps3make.cpp`, Windows y Linux, sin Docker ni Python) pide la ISO de USA de cada uno, la
comprueba, recorta de ella las letras del menú y arma el PKG con la carpeta `juego/` del zip. `port/tests/ps3make/run.sh` compara el paquete, byte a byte,
con los datos del disco, y prueba el rechazo de ISO equivocada, cortada y salida sin permiso.

**Para sacar una versión:** subir el número de `port/ps3/ps3version.h`, commit, y

    bash port/ps3/dev/build.sh pkg
    bash port/setup/ps3make.sh                 (en MSYS2 UCRT64 para Windows, y en Linux)
    python3 port/ps3/dev/release.py --key-file <clave privada> --news "Qué trae, en una línea"

Los cinco archivos de `port/build/ps3/release` van en un release de GitHub con la etiqueta `ps3-v<versión>`, marcado como el último: es el que el juego
consulta. La etiqueta no empieza con `v` para no disparar el release de PC. Al publicar hay que subir `main`: la licencia AGPL pide el código.

**Actualizar desde el juego:** L3+R3 > Juego > Buscar actualización (`port/ps3/ps3update.c`). Baja `EBOOT.BIN` y `EBOOT.BIN.dat`, comprueba la firma
Ed25519 y el SHA-256, y guarda los anteriores como `.old`. La clave privada no está en el repositorio; sin ella no hay actualizaciones, y habría que
repartir un PKG nuevo. Solo funciona instalado: en carpeta, webMAN muestra el juego como disco de solo lectura. El juego se detiene mientras baja.

**Falta ver en la consola:** una actualización de verdad. En RPCS3 funciona.

Las ISO traducidas y las modificadas entran desde la 0.1.2 (tareas 31 y 32).

## 27. Lo que salió en la prueba 15 — HECHA en RPCS3, sin probar en la consola

- **Iba lento.** Elegir 1920×1080 guardaba `video_mode=2` y volver a 720 no lo deshacía: la consola siguió mandando 1080p. Las medidas están en
  `rendimiento.md`. Ahora la salida es 1080p solo con esa escena, y el ajuste que quedó guardado ya no molesta.
- **Se callaba la música (disco latino).** Cada canción se cargaba entera, y en la consola el montón estaba lleno (41.658 KB) desde la primera pelea.
  Que la canción no cupo es una deducción: ese registro no lo anotaba y en RPCS3 no se repitió. Las de más de 5 MB se leen ahora por partes en 1 MB
  (`ps3audio.c`): en la misma pelea el montón baja de 39.746 a 32.030 KB. El registro anota cada canción y si no se pudo cargar.
- Esas 30 canciones son ADX versión 3, y su repetición no se leía: se habrían callado al terminar. `port/tests/ps3snd/ring.c` compara la
  lectura por partes con la entera, con y sin repetición.

## 28. Golpes, ki y 1920×1080 en marcha — HECHA en la simulación y en RPCS3, sin probar en la consola

- **Golpes y ki.** El registro 016 mostró que las intermedias se perdían por una cuenta equivocada, no por falta de chip (`rendimiento.md`, prueba 16).
  `video_fits` suma ahora lo que tarda cada imagen. Para comparar, `fps60_fit=0`. El humo pasa antes al lienzo reducido (`rsx_low_from`).
- **1920×1080 sin reiniciar.** El panel cambia la salida y la escena en marcha. En RPCS3, 720 → 1080 → 720 en plena dividida, con las capturas al
  tamaño correcto. En la consola falta ver que el televisor recupere la señal.
- `port/tests/ps3fight` volvió a correr: le faltaba `Port_ClashSquare` desde que existe esa opción.

## 29. Lo que salió en la prueba 17 — HECHA en RPCS3, sin probar en la consola

- **El cuelgue al cargar un escenario** era por memoria (`rendimiento.md`, prueba 17). `target_get` ya no reserva la profundidad en la PS3.
- **El aviso de R3 salía a la izquierda** del centro. `HudPrompt_DrawCue` marca ahora el centro antes de dibujarlo.

## 30. Ventana para crear el PKG y panel nuevo — HECHA (28-dic), sin probar en la consola

- **`bt3-crear-pkg`** abre una ventana al hacer doble clic (`port/setup/ps3make_ui.cpp`, SDL3 estático y Dear ImGui): se suelta la ISO, se elige la
  carpeta y las siete esferas marcan el avance. Con argumentos sigue siendo de consola. Se compila en la imagen `bt3-ps3make` (`port/setup/Dockerfile`).
- **Panel L3+R3** (`ps3panel.c`): nombre a la izquierda y valor a la derecha, con interruptores y barras. Las letras salen de `make_panel_font.py`; la
  textura pasó de 512×128 a 512×256, 256 KB más de memoria del chip. En RPCS3, 1920×1080 sigue entrando.

## 31. PKG con una ISO traducida — HECHA (28-dic) en RPCS3, sin probar en la consola

- La ISO latina «VL Final» fallaba al cortar las letras del menú extra de Opciones, porque sus letreros están traducidos. `ps3make.cpp` sigue ahora sin
  esas letras y el juego deja su menú propio; lo demás se cambia con L3+R3.
- Su PKG pasaba de los 4 GB de FAT32. Si pasa, `share_copies` guarda una sola vez las entradas iguales de `PZS3US2.AFS`: 41.430 de 65.201, 565 MB. El PKG
  queda en 3,76 GB y las 65.202 entradas dan lo mismo que en la ISO. El disco de USA no cambia.

## 32. El creador del PKG acepta cualquier ISO de USA — HECHA (28-dic) en RPCS3, sin probar en la consola

- El instalador de PC exige el mismo programa de USA, por suma. Ahora el de PS3 pide menos: que las secciones de `SLUS_216.78` estén donde el juego las
  busca (`check_program`) y que `DBZP.BIN` mida lo mismo. Si el contenido cambió, avisa «ISO modificada» y sigue; el juego lo anota en `bootlog.txt` y
  arranca (`plat_mem.c`, solo en PS3). El código cambiado por el mod no tiene efecto: el del port es nativo.
- Lee ISO con archivos en varios trozos y no se detiene por lo que no usa. Dice cuál es la que no sirve: europea, japonesa, Wii, comprimida, cortada,
  incompleta o de otro juego.
- Si aun juntando lo repetido el PKG pasa de 4 GB, lo hace igual y dice que se copie por red.
- La europea sola no sirve: las tablas del juego salen del programa de USA.

## 33. Panel en español y en inglés — HECHA (29-dic) en RPCS3, sin probar en la consola

- Los textos se escriben en español donde se usan y `Panel_Say` (`ps3panel.c`) busca su inglés en `ps3panel_en.h`. Un texto nuevo del panel lleva ahí su
  línea; `pad_test.c` falla si a una fila le falta o si algo no cabe.
- Fila «Idioma / Language» en Imagen, ajuste `panel_english`. Sin él manda el idioma de la consola: español, o inglés en cualquier otro.
- Las letras grandes de las pestañas y del título salen de `make_panel_font.py`, que solo lleva las que se usan.
- Es también la prueba de que una consola con el juego instalado recibe una versión nueva (0.1.3).

## 34. Elegir cómo se abre el panel — HECHA, sin probar en la consola

- En Controles > Abrir este panel, ✕ detecta el mayor conjunto de botones apretados a la vez. Al soltarlos guarda de 2 a 4 en `panel_buttons`, para
  los dos mandos. Si pasan 5 segundos sin apretar nada, queda la combinación anterior. L3 + R3 sigue abriendo y cerrando. Un valor inválido usa L3 + R3.
- Pasaron `padtest.sh` en `bt3-test-be` y la compilación del port. La prueba cubre la detección, ambos mandos, los botones de más, el cierre,
  los valores inválidos, los avisos y el espacio para los textos en español e inglés.
- Falta comprobar el mando y cómo se ve el panel a 480 y 1080 líneas en la PS3 Slim.
- «Medir esta escena» solo sale con `test_console_log=1`: a quien arma su propio PKG no le sirve.

## 35. Pedazos de ropa flotando — HECHA en RPCS3, sin probar en la consola

- En RPCS3 se repitieron la tira azul al ganar Goku niño de GT (7 en USA y VL local, escenario 16, pelea dividida) y los trozos de Paikuhan al
  recibir un golpe de Cell (107/61, escenario 6, una vista). El registro 020 anota Goku 10. En las dos copias locales, 10 carga SSJ4 y 7 reproduce
  la toma de la foto. La tira también salió por software, con `fps60=0` y con `meshes=0`.
- `ObjSeam_Draw` arma los dos pases de las costuras. En PS3 copiaba pares de palabras de 32 bits al revés dentro de cada entero de 64 bits del GIF.
  El GS leía Y como X y W como profundidad, y también cruzaba las palabras de color y textura. Ahora se ordenan al escribir el paquete. `seam_pack=0`
  recupera el comportamiento anterior para comparar en consola.
- La ISO VL local y USA tienen las mismas secciones de geometría y animación de estos modelos. En USA hay 73 trajes con costuras de 23 personajes.
  La ISO latina del registro 020 tiene un archivo de audio de otro tamaño que VL. Esta sesión no incluye una nueva prueba en PS3 Slim.
- A 720p, con bordes suaves e intermedias, la tira aparece en 30 de 96 capturas de la victoria y en 0 con el arreglo. Vuelve con `seam_pack=0`.
  En el mismo golpe a Paikuhan (imágenes 748 y 756 del emulador) desaparecen los pedazos del cielo. La comparación con el brillo desactivado
  conserva el mismo golpe en ambas tomas. `comparar.py` dio 18 de 18 imágenes idénticas para Cell/22 en dividida sin costuras. Los 54 BMP,
  incluidas las intermedias, coinciden byte por byte. Se revisaron también los personajes 56 y 69, ambos con costuras, en dividida.
- Capturas `t35-goku-antes.png`, `t35-goku-despues.png`, `t35-paikuhan-antes.png` y `t35-paikuhan-despues.png` en `port/build/pruebas/`.
  `test_chara1` y `test_chara2` toman el número de personaje más uno. `test_win_at` abre la victoria en el paso indicado y deja el resultado en pantalla.

## 36. Menú en línea de PS3 — HECHA, probada con dos RPCS3, sin probar en consola

- Tenkaichi Budokai Online aparece después de Duelo. Incluye partida rápida, abrir y unirse a una sala con código, reglas, chat y nombre. El idioma sigue al panel y el teclado se maneja con el mando. La velocidad en línea queda fija en 114 %.
- El modo 80 dibuja en el RSX. Los dibujos van al final de `EBOOT.BIN.dat` y se cargan a medida que aparecen. Las texturas se liberan al salir y antes de empezar una sesión. Se usa la fuente del panel para los textos propios del menú.
- `test_tbo=1` abre el menú al arrancar. Pasaron Docker y `port/tests/ps3tbo/run.sh` en QEMU big-endian. Los dos archivos caben en los 16 MiB por archivo que admiten los actualizadores de 0.1.1 a 0.1.4. Falta probar imagen, controles, sesiones y actualización instalada.
- Quedaron fuera el acceso por IP escrita, copiar y pegar, la actualización del PC, y entrenar durante la búsqueda. Los ajustes de rollback dependen del soporte de red de PS3.

## Sin resolver

En RPCS3, algunas pasadas a 720 con `test_size_turn=0` salen enteras con el brillo quemado (unas 5 de 60 desde que existe `rsx_low`; 0 de 14 antes).
La misma compilación sale bien en las demás. El dueño no lo vio en su consola. Si aparece, repetir la pasada y anotarlo.
El 27-dic, la misma escena en pausa salió quemada en 1 de 13 pasadas, con la vista reducida del brillo estirada a toda la pantalla. No depende de
`rsx_share_low`: con y sin él, las otras salen iguales. En esa pasada los informes del chip llegaban a tiempo y en las otras no: RPCS3 cambia de ritmo.
El 28-dic salieron quemadas 2 pasadas seguidas de la pelea de demostración y bien más de 20 de la misma compilación.
