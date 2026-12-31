# Rendimiento: qué cuesta y qué queda por ganar

Cada cifra dice de dónde sale: **consola** (registro de una PS3 Slim con la compilación 56b4b59), **modelo** (una lista
de una pelea dibujada bajo qemu por un PPE imitado, con sus cachés: `port/tests/ps3spu/ppe.c`) o **supuesto**. RPCS3 no
predice la consola: el mismo dibujo le cuesta un tercio. Sirve para saber si algo funciona, no para decidir en el PPU.

## Lo que costaba (consola, un combate normal, por paso de 33,3 ms)

| | dibujado | saltado |
|---|---|---|
| Lógica | 6,3-8,4 ms | igual |
| VIF | 10,2 | 4,8 |
| Programas VU | 3,9 | 0,4 |
| GIF | 4,5 | 2,3 |
| Subidas, resúmenes de memoria y texturas | 2,7 | 0,7 |
| Órdenes del RSX | 20,3 | 0 |
| **Dibujo en el PPU** | **41,7** | **8,2** |
| Chip gráfico, por imagen dibujada | 15-18 | |

Los dos hilos del PPU no se usaban a la vez. Salían 30 pasos y unas 12 imágenes por segundo.

El modelo no está calibrado: solo se han probado dos juegos de costes. Con 800 ciclos por línea de memoria y 25 por
escritura en vídeo da 38,4 ms para una lista así, cerca de esos 41,7; con los que se suelen dar, 400 y 13, da 26,4. Las
líneas «medidas» de la próxima prueba en la consola dirán los de verdad.

## Hecho

- **Hilo de dibujo** (`draw_thread=0` lo quita). El paso cuesta el mayor de lógica y dibujo, no la suma. Calculado:
  unas 22 imágenes por segundo en vez de 12, sin contar lo demás. `gs_core.c`, «The drawing's thread».
- **memcpy con la unidad vectorial** (`ps3memcpy.c`). El de newlib iba byte a byte si las dos direcciones no eran
  múltiplos de 8, y los vértices van a memoria de vídeo, que no tiene caché: 2,1 millones de escrituras sueltas por
  imagen, y ahora 0,15. De 38,4 a 21,3 ms por imagen (modelo; con los costes habituales, de 26,4 a 16,7).
- **Mallas que se quedan en memoria de vídeo** y estado del RSX recordado (`render3d.md`). Con lo anterior, 6,8 ms por
  imagen (modelo; 5,3 con los costes habituales) si la lista se parece a las de antes.
- **Orden de las instrucciones para un PPU en orden** (`tune-cpu=a2`) y sin puntero de marco: 2 % menos de trabajo y
  2,5 % menos de código, que se pierde en el ruido de cómo caen las funciones en la caché de instrucciones.

## Lo que queda, por orden

| | Cuesta hoy | Por qué se ganaría | Esfuerzo | Riesgo |
|---|---|---|---|---|
| 1. Medir otra vez en la consola | | lo de arriba cambia el reparto entero | nada | nada |
| 2. Imagen intermedia para 60 | una imagen más por paso | abajo, «Diseño» | alto | medio |
| 3. Resumir menos veces los mismos bloques | `blk_id` y `Gs_PageHash`, 0,7-1 ms (modelo) | lo más caro que queda | medio | medio |
| 4. Reiniciar el anillo de órdenes sin esperar al chip | hasta 6,5 ms una de cada muchas imágenes (calculado) | lo siguiente cabe delante de lo que el chip lee | bajo | medio |

## Lo que no merece la pena

- **-mcpu=a2 o pwr6**: usan instrucciones que el Cell no tiene (`isel`, `fcfids`, `lfiwax`...). Quitándolas una a una
  queda un 1 % sobre `tune-cpu`.
- **-O3** en `gs_core.c` y `gs_vu1.c`: nada (modelo).
- **Los SPU para el dibujo, por ahora**: lo que iban a quitar (deshacer los vértices, 0,4 ms; copiarlos a vídeo; leer la
  lista, 5 ms) ya no se hace en cada imagen. Lo que queda son 8 millones de instrucciones repartidas en treinta
  funciones llenas de decisiones, que es lo que peor hace un SPU. Volver a mirarlo si la consola dice otra cosa.
- **Juntar dibujos con el mismo estado**: el de Vita no ganó; aquí casi todos cambian de textura.
- **El chip gráfico**: no era el límite entonces; desde la prueba 4 sí lo es (render3d.md).
- **Juntar en memoria las funciones del dibujo**: el código que toca una lista ocupa 70 KB y la caché de instrucciones, 32.
  Puestas en el mejor orden, de 5,29 a 5,18 ms (modelo), y en la consola la comparte además el hilo del juego.

## Diseño: imagen intermedia para 60 (`fps60`, 0 por defecto)

**Estado.** Hecho: la mezcla (`gs_interp3d.c`, `port/tests/ps3interp`), el paso de dos imágenes por paso a la pantalla
(`ps3video.c`, `port/tests/ps3video`) y las órdenes que lo unen (`between` en `gs_rsx3d.c`). Corre en RPCS3 en combates enteros y
divididos, menús, pausa y K.O. Con `fps60=0` las órdenes del RSX y las imágenes son las mismas que sin ella.
**[consola]**, prueba 6, a 448: 54,9 y 51,2 imágenes por segundo la pelea entera, 57,7 la dividida con bordes suaves; llega
a 60 y se cae a ratos. A 720 no hubo intermedias (29,5): el chip tarda 19-26 ms por imagen.

**Por qué se caía.** No por falta de tiempo. Cada paso que salía un poco tarde quitaba la intermedia del siguiente para
recuperar el retraso, y volvía a pasar enseguida; y cada racha lenta la quitaba el doble de rato que la anterior. `ps3video`
con los tiempos de esa prueba lo repite (55,7 y 55,9). Ahora se queda atrás un refresco y solo lo recupera tras 30 pasos
seguidos con sitio, o cuando sobran dos refrescos: **59,9 y 59,8 (simulado; en la consola, sin medir)**. A cambio, el mando
tarda de media 81 ms en vez de 66 en la entera y 73 en la dividida (simulado).

**Qué es.** El juego sigue calculando 30 pasos por segundo. Entre las imágenes n-1 y n se enseña otra con los modelos y la
cámara a medio camino. No se inventa el futuro: hay que tener n antes de enseñar la intermedia.

**Cómo lo hace el PC** (`gs_draw.c`, `interp_*`). Guarda la lista de dibujos, empareja cada bloque de constantes de n con el de
n-1 que dibuja la misma malla (firma de sus primeros vértices; entre iguales, los huesos más parecidos), mezcla las matrices
y vuelve a dibujar todo dos veces. La cámara va por la raíz cuadrada de su cambio, no por la media de las matrices, que
encoge el escenario en los giros. Los efectos, que el juego ya transforma él mismo, se emparejan pieza a pieza.

**Aquí, lo más barato.** No hay lista de dibujos que repetir: están las órdenes del RSX, ya hechas. Mientras se recorre la
lista se anota dónde cae cada bloque de constantes y de qué malla es. Al acabar:
1. n se dibuja como hoy, pero en un búfer que espera;
2. sus órdenes (menos las de la pantalla, que quedan entre la escena y el HUD) se copian a un búfer aparte, se cambian en la
   copia las constantes por las mezcladas y el destino, y el RSX las ejecuta con una llamada (`rsxSetCallCommand`). Ni lista,
   ni estados, ni texturas, ni vértices otra vez. Basta un búfer: el paso siguiente no empieza a dibujar hasta que el RSX
   ha acabado este;
3. el RSX enseña la intermedia y, un refresco después, n. Las esperas van en sus órdenes (`gcmSetWaitFlip` antes de cada
   `gcmSetFlip`), no en el PPU, que solo espera a que el paso anterior esté dibujado. `gcmSetFlipImmediate` no sirve: la
   libgcm del sistema lo rechaza (visto en RPCS3, que la ejecuta tal cual).

**Emparejar.** Una malla que se queda en memoria de vídeo tiene ahí un lugar fijo: ese es su nombre. Lo que se hace nuevo en
cada imagen (programas 94, 104 y la sombra), por la firma del PC. Cada mitad de la pantalla dividida, con su cámara.

| Caso | Qué hace |
|---|---|
| Corte de cámara | sin intermedia: n sale en su lugar. Se sabe por el cambio de la cámara (más de 300 píxeles) o, sin escenario, por los luchadores |
| Teletransporte | la pieza que salta más de media pantalla se queda en n: aparece ya en su destino. Si solo cambia de distancia se ve un paso a tamaño intermedio, como en el PC |
| Malla que no estaba en n-1 | del escenario, con la cámara; de un luchador, en n |
| HUD y textos | los de n en las dos: a 30, como hoy |
| Efectos (polvo, auras, rayos, agua) | primera versión: los de n. **Se verán temblar respecto a lo que rodean** al mover la cámara; la segunda los empareja por piezas, como el PC |
| Cámara que cruza el suelo entre n-1 y n | el PC lo mira triángulo a triángulo; aquí esos vértices están en memoria de vídeo, lentísima de leer. No se mira |

**Retraso del mando: lo decide el usuario.** Desde que se lee el mando hasta que se ve la imagen que responde (calculado con 7 ms
de lógica, 7 de dibujo y 7 de chip; nada de esto está medido en la consola):

| | `late_input=0` (hoy) | `late_input=1` |
|---|---|---|
| `fps60=0` | 50 ms | 33 ms o menos |
| `fps60=1`, la intermedia (medio movimiento) | 50 ms | 33 ms |
| `fps60=1`, la imagen completa | **67 ms** | **50 ms** |

Es decir, un refresco más, contando refrescos enteros. **De media son 24 ms** (`port/tests/ps3video`, pantalla y chip
simulados, los mismos 7 ms: de 22,4 a 46,4 ms desde que empieza el dibujo), porque la intermedia también se dibuja antes.
`late_input` («Low input lag» del PC: el mando se lee al final de la espera y no al principio) lo compensa: las dos cosas
juntas quedan como hoy. En PS3 da la misma pelea y quita los 33 ms de espera entre el mando y la lista
(`port/tests/ps3fight/late.sh`); en la consola está sin probar. Si dibujo y chip no caben en un refresco, con
`late_input=0` son 83 ms.

**Coste por paso.** Los mismos combates en RPCS3 con `fps60` a 0 y a 1; el chip es la suma de las dos imágenes:

| | PPU, la intermedia | Chip, 448 líneas | Chip, 720 líneas | Órdenes copiadas |
|---|---|---|---|---|
| Entera | 0,44-0,48 ms | de 4,2 a 6,6 ms | de 3,5 a 6,4 | 280 KB |
| Dividida | 0,85-0,88 | de 6,7 a 11,5 | de 5,9 a 11,2 | 500 KB |

- PPU: 2,4 ms en el modelo para una lista de pelea entera (de 7,7 a 10,0), de 33,3. En el hilo de dibujo.
- Chip: no cabe. **[medido en la consola]** una imagen a 448 líneas son 23 ms (20 dividida) y dos piden 12 o menos cada
  una. Con `scene_height=720`, cuatro veces los píxeles, sin medir. RPCS3 dibuja con la tarjeta del PC.
- Memoria: ninguna de la principal que quede libre (el sitio de la copia es 1 MB del búfer de órdenes, que ya estaba), 0,5 MB del
  montón de C y dos búferes de pantalla más, 7 MB de vídeo a 720p (calculado; con `scene_height=720` quedan unos 37).

**Cuándo no la hay.** En los pasos que duran un refresco (menús); en un corte de cámara; tras un paso saltado, un cambio de
`scene_height`, una pantalla dibujada por programa, un reinicio de las mallas o una captura para un fundido; y durante un
cuarto de segundo, luego el doble y así hasta 4 s, cuando los pasos salen a más de 37 ms de media con ella. Un paso suelto que
llega tarde atrasa a los siguientes un refresco; cuándo se recupera, arriba.

**Agua y lava del escenario.** El juego las dibuja con sus vértices ya transformados, pegadas al suelo. En la intermedia el
suelo tenía otra cámara y la lava salía a través (Namek destruido). `eft_c.c` y `eft_d.c` las marcan (`GS_PRIM_SURFACE`) y van con
`surf.vp`, que les da la cámara de la intermedia: la mancha pasó del 1,7 % de la imagen al 0,02 % (RPCS3, 136 capturas). Sin
comprobar en la mitad de abajo de la dividida.

**Mirarla.** `test_capture_every=N` guarda en cada captura tres imágenes: la del paso anterior, la intermedia y la de este paso. El
registro cuenta las intermedias y su tiempo de PPU («intermedia»). `port/tests/ps3fight` con `fps60=1` comprueba, orden por orden,
que en la copia solo cambian constantes, el búfer de destino y los saltos sobre las páginas compartidas de brillo y desenfoque.

## Cómo medir

- `test_console_log=1`: cada tramo de pelea con sus partes, y al arrancar dos líneas «medidas» con lo que cuestan en
  esa consola las escrituras en vídeo, las copias, una línea de memoria, los cerrojos y un SPU (`ps3bench.c`).
- `test_bench=N`: dos combates iguales en todas las compilaciones, uno entero y otro dividido.
- `TRACE=1 port/tests/ps3spu/draw.sh`: milisegundos de una lista guardada (`capture.sh`), por función y por motivo:
  trabajo, memoria, vídeo, saltos, código. Los costes se cambian con `PPE_COST`.

## Prueba 9 (24 de diciembre), pantalla dividida, 60 y bordes suaves

**[consola]** commit fca2a67, contra la prueba 8. Medias de cada resumen:

| Escena | Imágenes por segundo, antes | Ahora | Chip por paso, ahora |
|---|---|---|---|
| 448 y automática | 58,0-58,3 | 59,2 | 16,7-17,2 ms (dos imágenes) |
| 576 | 53,0-53,7 (casi todo sin bordes suaves) | 55,0-55,6 | 25,6-25,8 ms (dos imágenes), 8 % de pasos tarde |
| 720 | 30,8-33,4 | 31,9-32,7 | 19,8-20,2 ms (casi siempre una sola imagen) |

- El hilo de dibujo bajó de unos 23 a unos 20 ms por paso: constantes de 2,9 a 1,0; GIF de 6,6 a 4,8.
- A 720 el chip apenas bajó (21,1 a 19,8-20,2 ms, no los 5-8 que se estimaban) y por eso casi nunca cabe la imagen intermedia: hacen falta unos 15.
- Dónde se va una imagen a 720: efectos 5,3-7,7; bordes suaves y salida 3,3; escenario 1,1-2,4; contorno 1,8; luchadores 1,6; niebla 1,2-1,6; HUD 0,9-1,7.
- Siguiente paso: una escena de 960×720 (un 25 % menos de píxeles) con el HUD a 1280×720, y juntar contorno y bordes suaves.

## Prueba 10 (25 de diciembre), pantalla dividida, 60 y bordes suaves

**[consola]** PS3 Slim, compilación 53cdbf0 según la prueba del dueño. `registro_007.txt` tiene las peleas. `registro_006.txt`
solo llegó a menús. Ambos están en `port/build/pruebas/consola10/`. La prueba 9 corresponde a `registro_005.txt`.

| Escena | Imágenes por segundo, prueba 9 → 10 | Tiempo medio de texturas por paso dibujado | Muestras de pasos lentos con más de 4 ms de texturas |
|---|---|---|---|
| Automática | 58,4–59,2 → 59,6 aprox. | 1,69 → 0,10 ms | 13 de 21 → 0 de 6 |
| 576 fija | 55,0 → 56,5 | 1,71 → 0,29 ms | 0 de 13 → 0 de 12 |
| 720 fija | 31,9–32,7 → 33,2 | 2,09 → 0,20 ms | 8 de 25 → 1 de 12 |

Se usó `registro.py` para ubicar los tramos y resúmenes. Para texturas se tomaron los tramos de dividida en fase 3,
agrupados por el ajuste de escena de «opciones del chip» (0 es Automática). Los tiempos se ponderaron por pasos dibujados.
Las muestras lentas se ubicaron por la hora del paso, entre el encabezado del tramo anterior y el del tramo en cuestión.
El registro guarda solo algunas muestras lentas por tramo. Los fps fijos salen de los resúmenes de combate. En Automática se
estimaron con los pasos dibujados más las intermedias, divididos por el tiempo entre encabezados. Las peleas duraron distinto.

- **Texturas.** Bajaron el tiempo medio y las muestras costosas en Automática y 720. La prueba 9 carece del contador de
  reconstrucciones. En la 10, «texturas RSX» contó 680 hechas en Automática, 1.334 a 576 fija y 975 a 720 fija en esos
  tramos, con cero repeticiones detectadas en menos de 30 pasos y cero texturas sin sitio. Hubo 69, 373 y 0 expulsiones de
  caché, respectivamente. Aún hubo pasos de texturas de hasta 12,2 ms a 576 y 11,7 ms a 720.
- **Automática.** En dividida, las subidas de 448 a 576 que terminaron bajando a 448 duraron 0,52–7,36 s en la prueba 10.
  En la 9 duraron 0,25–7,98 s, con tres vueltas en menos de medio segundo. Los amagos más cortos mejoraron. La proporción
  a 576 en la primera pelea dividida bajó del 22 % (333 de 1.519 pasos dibujados por tamaño) al 16 % (235 de 1.514), con
  cerca de 60 fps en ambas. La prueba 10 solo trae una pelea dividida en Automática. Los cambios posteriores corresponden
  a pelea entera. Falta repetir la misma pelea para medir cuánto se sostiene 576 con igual carga.
- **Parada en menú.** En `006`, a 720, el registro marca 8 y 16 s sin avanzar el refresco (3792), con los punteros de
  lectura y escritura del RSX iguales. El sistema pidió cerrar a los 102,9 s, y el juego cerró sin registrar recuperación.
  `007` cerró normalmente tras 998 s. `001` y `003` ya registraban paradas de menú con otro archivo. La causa sigue abierta.
  En `007` no aparece «thrown out». Hay dos dibujos sin sitio en dividida, frente a tres en la prueba 9.
- **Prioridad para la meta.** A 720 fija el chip sigue en torno a 20 ms por paso, casi siempre con una sola imagen. La
  prioridad sigue siendo medir la escena de 960×720. Los 60 fps a 720 en dividida con bordes suaves siguen pendientes.

## Efectos a 1280×720 en dividida (tarea 6)

**[Consola]** Los 5,3–7,7 ms por imagen de la prueba 9 en dividida a 720 corresponden a toda la sección «efectos y 2D».
Incluye las mezclas finales del brillo y del desenfoque, además de las partículas. El registro de la Slim da el tiempo del conjunto.

**[Banco de pruebas]** En la segunda pelea de `ps3fight` bajo QEMU (`test_bench=600`, `test_draw_every=1`, `scene_height=720`,
`scene_width=1280`, `fps60=1`, `smooth_edges=1`, `rsx_low=1`), un observador externo registró las 54.659 llamadas a
`rsxDrawVertexArray` de `SEC_EFFECTS` en 685 imágenes principales. El reloj de combate se detiene a ratos. Todas las
llamadas fueron triángulos del programa GS (`type=5`, `prog=0`). Se excluyeron los borrados y la repetición de órdenes
para las intermedias.

**Cinco dibujos con mayor cobertura calculada.** Se contó el centro de cada píxel dentro de cada triángulo, con la escala,
el desplazamiento y el recorte del destino. Cada capa vuelve a contar, incluso si después falla la prueba de profundidad
o el texel es transparente. Las cinco órdenes dibujan en los 637×720 píxeles de la derecha, con prueba de profundidad
y sin escribirla. El orden estima demanda de mezcla. Para medir el tiempo de cada dibujo falta la consola.

| Reloj de pelea | Imagen / dibujo | Textura y color de los vértices | Mezcla | Triángulos | Píxeles con repeticiones |
|---|---|---|---|---:|---:|
| 124 | 812 / 52 | 32×32 café | Alfa | 48 | 5.481.940 |
| 125 | 813 / 45 | 32×32 café | Alfa | 48 | 5.184.376 |
| 122 | 810 / 59 | 32×32 café | Alfa | 32 | 4.626.960 |
| 484 | 1256 / 115 | 32×32 de verde a blanco | Suma | 78 | 4.504.785 |
| 123 | 811 / 49 | 32×32 café | Alfa | 32 | 4.377.312 |

Las partículas café aparecen en cuatro imágenes seguidas tras los golpes de los pasos 105 y 106. Usan la misma dirección
y firma de textura (`1a1a1678`). Las verdes y blancas (`b204cd18`) aparecen dos pasos después de que el otro luchador
recibe daño. El color y la mezcla sugieren polvo y un destello, respectivamente. Alfa (`0x45`) mezcla origen y fondo
por el alfa del origen. Suma (`0x215`) agrega el origen multiplicado por su alfa al fondo. Si todos los píxeles del
mayor dibujo pasaran, leer y escribir 4 bytes de color por píxel sumaría 43,9 MB, sin contar textura, profundidad ni caché.
El área de los triángulos recortados da valores a menos del 0,1 % del conteo de los cinco dibujos.

**Carga habitual.** En promedio hubo 7,53 millones de píxeles por imagen en la sección, 7,45 millones con mezcla.
Las cinco órdenes de la tabla sumaron el 0,47 % de la cobertura con mezcla de toda la pelea. Tres dibujos de 921.600
píxeles cada uno se repitieron en las 685 imágenes y sumaron el 37,1 % de esa cobertura. Son las dos sumas de brillo
(`0x115`, escenario y objetos) y el desenfoque por distancia (`0xC5`, alfa del destino, con descarte por profundidad).
Aplicar el lienzo reducido sobre la escena (`low_end`, `0x23`) sumó en promedio otro millón por imagen.

**Propuesta para probar.** En 43 imágenes, incluidas las cinco de la tabla, se aplicó dos veces el lienzo de 512×448
a la izquierda y ninguna a la derecha. Esas imágenes promediaron 16,77 millones de píxeles con mezcla, 7,08 millones
solo en la vista derecha a 720. `low_begin` admite dos inicios por imagen. Probar reservar el segundo para la derecha, midiendo
también cuánto trabajo vuelve a 720 en la izquierda. Comparar humo, luces y bordes contra el suelo en ambas vistas y en
la intermedia. El ahorro queda por medir en la Slim.

El observador y el lanzador locales son `port/build/pruebas/t6observer.c` y `t6fight.sh`. El contador `t6fx/count.c`
lee los estados y vértices de `t6fx/fx.bin`. En `t6fx/draws.csv`, filtrar `frame` de 688 a 1372 y ordenar `pixels`
de mayor a menor. `draw` empieza en 1 dentro de la sección por imagen. `frame` es el número `picture` de `log.txt` más uno.

## Prueba 11 (26 de diciembre): 960×720 y 1280×720 en dividida

**[PS3 Slim]** `F:/BT3_REGISTRO/registro_008.txt`, copiado a `port/build/pruebas/consola11/registro_008.txt`.
Salida a 1280×720, pantalla dividida, bordes suaves y `fps60=1` durante los resúmenes. El juego cerró normalmente.

| Escena | Tiempo del resumen | FPS presentados | Pasos tarde | Tiempo medio del chip por paso |
|---|---:|---:|---:|---:|
| 1280×720 | 51 s | 41,3 | 7 % | 24,8 ms |
| 960×720 | 55 s | 50,8 | 6 % | 25,0 ms |
| 960×720 | 103 s | 51,4 | 9 % | 26,1 ms |

El resumen de 103 s acumula tiempo del tamaño de 960×720. A 1280×720, la prueba 10 dio 33,2 fps. Las peleas tuvieron
acciones distintas. En los primeros tres tramos largos a 1280×720, 637 de 1.483 pasos dibujados tuvieron intermedia. En los
dos primeros tramos largos de fase 3 a 960×720 fueron 1.092 de 1.195. El aumento de intermedias influye en el tiempo medio del chip.

En tramos activos, «efectos y 2D» llegó a 15,5 ms a 1280×720 y 17,9 ms a 960×720. El contorno pasó de 1,91 a 1,44 ms por
imagen y la ampliación de 3,29 a 3,00 ms. El tramo de 271,717 s también tuvo un pico de 16,4 ms de texturas y expulsiones,
con cero faltas de espacio. Para atribuir el aumento de fps a un cambio específico, falta repetir la misma pelea.

## Pasada reducida extra a la derecha (tarea 10)

La tarea 23 reemplazó este ajuste por `rsx_low_more`. Quedan aquí las medidas de entonces.

Si las dos pasadas reducidas ya se usaron, `rsx_low_right=1` permite abrir una tercera cuando un triángulo de la vista derecha
cubre al menos un octavo de esa vista. Eso conserva las pasadas que ya se usaron a la izquierda. El registro cuenta las mezclas
de cada lado y estima la cobertura de la pasada extra, con su copia de profundidad, borrado y mezcla final.

**[Banco de pruebas]** A 1280×720, en la misma pelea de 600 pasos de la tarea 6, hubo 99 aperturas extra en 685 imágenes
principales de la dividida. El contador de cobertura bajó de 5.158 a 4.984 millones de píxeles para «efectos y 2D» en total.
Si además se suma el borrado de 512×448 por cada pasada extra, la baja estimada es de 151 millones de píxeles (2,93 %).
Con ese costo incluido, el conteo bajó en 56 de los 99 cuadros afectados. El contador incluye capas superpuestas y no mide tiempo del chip.

A 960×720, con los mismos pasos, hubo también 99 aperturas extra. La baja estimada fue de 82 millones de píxeles (1,96 %)
después de sumar los borrados. En 46 de esos 99 cuadros bajó la cobertura neta. Los trazados están en `t6fx`, `t10qemu1280`,
`t10qemu960v0` y `t10qemu960v1`, dentro de `port/build/pruebas/`.

**[RPCS3]** Terminaron las peleas entera y dividida en los dos tamaños, con bordes suaves e intermedias. Coincidieron los 90 pares
por tamaño que eligió `comparar.py`. Las acciones del emulador fueron distintas a las de QEMU y el contador de pasadas extra quedó en cero.
La opción queda apagada por defecto hasta poder comparar la imagen con la pasada activa y medir el ahorro en la Slim.

## Prueba 12 (registros 009 a 011 de la Slim)

El 009 corresponde al ejecutable anterior. El 010 y el 011 se identifican como la compilación de `main` del 26 de diciembre a
las 22:19:22. Los tres arrancaron con salida de 1280×720. La lista de tamaños del panel omite 1920×1080 en esa salida.

En el 011, a 1280×720, el resumen de pantalla dividida marcó 31,8 fps. A 960×720 marcó 46,2 fps en 120 s antes del cuelgue.
El resumen final a 960×720 incluye la parada y por eso baja a 37,8 fps. En la misma sesión, a 576 líneas marcó 59,6 fps y a
448 líneas 59,3 fps, ambos con bordes suaves. Son tramos con acciones distintas.

En cuatro tramos activos de 20 s a 1280×720 hubo 213 intermedias en 2.371 pasos. El registro atribuye 2.124 omisiones al descanso
que sigue a pasos lentos. A 960×720 se vieron tanto 570 intermedias en 588 pasos como 34 en 576. En el primero, «efectos y 2D»
tomó 18,6 ms por imagen en la muestra. El registro no marca L2 ni identifica el aura por separado, así que falta reproducir la
carga para separar el costo del efecto y la decisión de suspender intermedias. La pasada experimental de efectos estuvo inactiva.

A los 529,161 y 537,435 s, el registro 011 informó 8 y 16 s sin avance. La partida esperaba al hilo de dibujo y el hilo decía
«foto: escribir BMP». Entre muestras avanzó la referencia del RSX y sus punteros de lectura y escritura coincidieron. La foto 02
se informó a los 552,332 s y, 622 ms después, se registró la solicitud de salida. La foto de 1280×720 muestra el efecto detrás de
Goku terminando cerca de x=1190, con una franja del escenario a la derecha. La toma se hizo durante una pausa de la pelea.

## Comparación con L2 (tarea 17)

**[RPCS3]** Se repitió la misma entrada de mando a 960×720 y 1280×720, con pantalla dividida, bordes suaves e
intermedias activadas. En las dos corridas el jugador 1 pasó 320 pasos activos de la dividida en la acción 55
(cargar ki). El registro del dibujo corta los tramos en puntos distintos. Las cifras son del tramo de fase 3:

| Escena | Intermedias / pasos dibujados | Intermedias omitidas por atraso | Dibujos de «efectos y 2D» | Cobertura de «efectos y 2D» por imagen |
|---|---:|---:|---:|---:|
| 960×720 | 270 / 310 | 39 | 163 | 22,57 Mpx |
| 1280×720 | 225 / 333 | 108 | 158 | 24,85 Mpx |

En esos tramos el emulador no registró omisiones por descanso. Con una carga de dibujo parecida, la escena más ancha
tuvo más cobertura de efectos y perdió más intermedias por atraso. Los tiempos de RPCS3 no se extrapolan a la Slim.
Los registros y la entrada del mando están en `port/build/pruebas/runs/t17-ki960-v2`, `t17-ki1280` y `t17-ki-mandos.txt`.

## Prueba 13 (registros 012 y 013 de la consola, 27-dic)

**[consola]** Dividida, 60 y bordes suaves, versión con los recortes de la tarea 19. Son peleas distintas entre sí y con las de la prueba 12.

| Escena | Imágenes por segundo | Tiempo de pelea |
|---|---:|---:|
| 448 líneas | 59,3 | — |
| 576 líneas | 59,4 | 7 s |
| 960×720 | 55,6 | 42 s |
| 1280×720 | 49,4 | 69 s |
| 720, ancho automático (1231 de media) | 56,9 | 13 s |
| 1920×1080, sin intermedias | 14,9 | — |

El medidor, con la pelea en pausa, dio 29,0 ms por par a 1280×720 y 24,9 a 960×720: caben. A 1280 los primeros 20 s fueron a unos 57 y los
últimos 5 a unos 30. En esos tramos «efectos y 2D» subió de 2,5 a 12,4 ms por imagen, con «humo reducido» casi en 0 y los luchadores
en la acción 262 (cargar o lanzar un rayo). A 960×720 pasó lo mismo (12,9 ms). La causa está en la tarea 23.

El segundo medidor de esa sesión falló: empezó con el ancho automático en 1200 y `scene_size` solo aceptaba 960 como ancho fijo.

## Prueba 15 (registro de la consola, 28-dic)

**[consola]** Dividida, 60 y bordes suaves, versión con los rayos reducidos (tarea 23), **pero con la salida HDMI en 1920×1080** por un ajuste que
quedó guardado (tarea 27). No sirve para juzgar esa versión: falta repetirla con salida a 720p.

| Escena | Imágenes por segundo | Prueba 13 (salida 720p) |
|---|---:|---:|
| 448 líneas | 58,7 | 59,3 |
| 576 líneas | 44,7 | 59,4 |
| 960×720 | 32 | 55,6 |
| 1280×720 | 30 | 49,4 |
| 720, ancho automático | 30,4 | 56,9 |

Con salida a 1080p, ampliar la imagen pasó de 2,4 a 4,7 ms y el HUD de 1,0-1,3 a 4-7 ms por imagen: la imagen intermedia ya no cabía.

## Prueba 16 (registro 016 de la consola, 28-dic)

**[consola]** Salida 720p, escena de 1280×720, 60 y bordes suaves. Seis tramos en dividida: 51,0 / 46,3 / 50,8 / 48,4 / 47,1 / 46,7 imágenes por
segundo (prueba 13: 49,4). Pantalla entera: 41,9. El chip tarda 15,5-16 ms en una imagen y 27-28,8 ms en el par.

Casi todas las intermedias que faltaron fueron por «descanso» (843 de 861 en un tramo), no por atraso. En los golpes y al cargar ki la imagen
sube a 17-18 ms por los efectos, pero la intermedia sigue en 13-14 ms, porque reutiliza el humo y el brillo del paso. La regla multiplicaba
el tiempo de la imagen por casi dos y creía que no cabía. Desde la tarea 28 suma los dos tiempos medidos.

**[simulado]** Con esos tiempos, `port/tests/ps3video` da:

| Caso | Regla anterior | Suma |
|---|---:|---:|
| Golpes de un segundo cada dos, imagen de 18 ms | 46,3 | 55,0 |
| Imagen de 16,5 a 20 ms todo el rato | 35,5 | 54,2 |

El retardo del mando en esos ratos sube a unos 88 ms de media, porque se usan las pantallas de reserva. Falta el registro de la consola.

## Prueba 17 (registro 017 de la consola, 28-dic)

**[consola]** Salida 720p, 60 y bordes suaves, versión con la cuenta corregida (tarea 28).

| Pelea | Imágenes por segundo | Prueba 16 | Peor segundo |
|---|---:|---:|---:|
| Dividida, 1280×720 | 57,1 | 46,3 a 51,0 | 31,9 |
| Dividida, 720 con ancho automático (medio 1112) | 57,6 | — | 29,9 |
| Pantalla entera, 1280×720 | 51,5 | 41,9 | 39,9 |
| Dividida, 1920×1080 | 17,1 | — | 5,8 |

El cambio a 1080 y la vuelta, sin reiniciar, funcionaron en su televisor. Procesador a 45 °C y chip a 54 °C como máximo.

Lo que falta para 60 fijos, por imagen: el humo cerca de la cámara (hasta +3,9 ms), los rayos de energía (acción 263, hasta +8,9 ms) y los costos
que no dependen de la pelea: ampliar con bordes suaves 2,4 ms, contorno 1,2, HUD 1,3 a 1,6.

**El cuelgue de esa sesión** fue por memoria. El montón C estaba en 41.102 de 41.984 KB: cada superficie del GS pedía 4 MB para una profundidad que en
la PS3 nadie lee. Al cargar otro escenario no cupo y el juego quedó detenido. Sin esa reserva, **[RPCS3]** la misma pelea ocupa 1.578 KB. Falta verlo en la
consola.

## Prueba 18 (registros 018 y 019 de la consola, 28-dic)

**[consola]** El registro 018 es de la 0.1.0 instalada desde su PKG, el primero en una PS3 real: instala, abre, lee los 9 archivos y cierra bien.

| Pelea, 0.1.0 instalada, pantalla entera | Imágenes por segundo | Peor segundo |
|---|---:|---:|
| 720 con ancho automático (medio 1024) | 57,5 | 32,9 |
| 1280×720 | 49,1 | 29,9 |
| 1920×1080 | 14,6 | 13,7 |

El montón C cierra en 7.134 KB; en la versión anterior, en 41.102. Falta la prueba de varias peleas cambiando de escenario.

El registro 019 es de la versión **anterior**, abierta en carpeta desde webMAN. Dividida: 58,0 con ancho automático (medio 1185) y 53,9 a 1280×720.
La dividida de la 0.1.0 sigue sin medir.

## Prueba 20 (registros 020 y 021 de la consola, 29-dic)

**[consola]** La 0.1.1 instalada desde un PKG hecho con una ISO traducida, a 720p, 60 y bordes suaves:

| Pelea | Imágenes por segundo | Peor segundo |
|---|---:|---:|
| Dividida, 1280×720 fijo (tres peleas de 47 a 89 s) | 56,0 / 56,8 / 58,2 | 30,9 / 30,9 / 46,9 |
| Dividida, ancho automático (medios 1016 y 990) | 57,9 / 57,8 | 33,9 / 29,9 |
| Entera, ancho automático (medio 961 a 1025) | 58,5 a 59,3 | 31,9 a 53,3 |

El dueño dio la meta por lograda con esta prueba. Siguen los bajones cortos en golpes grandes y rayos de energía. Varias peleas seguidas cambiando de
escenario, sin cuelgues; el montón C no pasó de 7,6 MB y cierra en 4,7.

El registro 021 ya es de la 0.1.3, bajada e instalada desde el juego: la primera actualización comprobada en la consola. Entera: 57,2 (medio 970).

## En línea (registro 030 de la consola, 30-dic)

- **[consola]** En línea se juega al 114 %: un paso dura 29,3 ms. Con dos imágenes por paso son 68 por segundo y la pantalla muestra 60. La cola se
  llenaba y el juego se saltaba pasos enteros, unos 3 por segundo.
- **Hecho.** `Port_Ps3VideoBetween` omite una intermedia de cada cuatro (`sCredit`), y `video_fits` mide contra lo que dura el paso. Cuando el chip va
  justo hace una intermedia cada dos pasos en vez de ninguna (`sTight` 2).
- **[simulado, `port/tests/ps3video`]** Pasos saltados: de 2,8 por segundo a 0. Retraso de la imagen: de 86 a 81 ms en el caso del registro y de 93 a 58
  en uno liviano. Con todos los pasos caros: de 34 a 60 imágenes por segundo. Golpes en dividida: 2 imágenes más, con 10 a 14 ms más de retraso.
- El aura cargada apagaba el humo reducido durante 300 imágenes: ver `rsx_copy_alpha` en `render3d.md`.
- **Queda.** Las presentaciones y los remates sin contorno (`sLate` en 0) pintan de 10 a 15 pantallas de luces a tamaño completo. Sin mirar la
  profundidad de esas luces no es seguro pasarlas al lienzo reducido.
- **Falta** el registro de la consola con todo esto.

## Medidas nuevas del registro y texturas rehechas (30-dic)

- Con `test_console_log=1` cada tramo dice además: la imagen intermedia por partes; cuánto esperó el dibujo al chip y a la pantalla; cuánto estuvo el
  chip parado por la pantalla o sin órdenes; y cuántos refrescos duró cada imagen, que es el ritmo que se ve. Las imágenes lentas llevan sus esperas.
  Los tiempos de RPCS3 no valen: falta un registro de la consola.
- **[RPCS3, escenario 14, 50 s de pelea]** Cerca del 42 % de las texturas que se rehacían daban el mismo dibujo: se reconocían por la página entera, y
  bastaba que cambiara una vecina. Con `rsx_tex_blocks` bajan de 6 685 a 4 118. Las peleas no salen idénticas de una corrida a otra.
- Conservar más tiempo las versiones viejas no ganó nada con la reserva llena (6 861 contra 6 902). Pasar por alto las usadas en los últimos 30 pasos
  quedó dentro de lo que varía una pelea de otra, y cuesta más búsquedas al procesador. No quedó ninguna de las dos.
- El aro a la altura de la cintura al cargar ki es del juego (`EftCharge_SpawnParts`, nodo 3 del luchador): sale igual por software.
