# Renderer 3D en el RSX (tareas 3.3 y 3.4)

La pelea entera y los menús se dibujan en el RSX (`port/ps3/gs_rsx3d.c`). **[medido]**: visto en RPCS3. **[consola]**: RPCS3
no puede decirlo. La referencia de imagen es el rasterizador por software, salvo en `TEST.DATE` y `FBA`, que no tiene: allí la barra de ki sale siempre llena y el cielo, más claro.
Comparar: `test_rsx3d_pair=N` dibuja una lista de cada N dos veces, por software y en el RSX, y guarda las dos. `rsx3d=0`: software.
El PC, en el contenedor de `referencia/`: `BT3_DEMO=1 BT3_GS=1 BT3_GS_FROM=<fotograma> BT3_SHOT=<cada cuántos>`.

## 1. Dónde se engancha

- Con `sGpu` a 1, `gs_core.c` envía cada primitiva a `GsGpu_Draw` y `gs_vu1.c` cambia los programas de VU1 por `GsGpu_DrawVu0/4/6`.
- Pelea y menús van por aquí; al software solo los fotogramas con una imagen subida directa a la pantalla (vídeo de
  fondo) y los 8 siguientes. Se decide al acabar cada fotograma (`Gs_Rsx3dNext`): su borrado llega antes que su lista.
- Se dibuja en el orden de llegada. Lo no soportado se omite y se cuenta (`skipped pass / work / room / later / alpha`).

## 2. Destinos

| Destino | Formato | Tamaño | Uso |
|---|---|---|---|
| Imagen | A8R8G8B8 + Z24S8 | 512×448 en 512×512, 1024×576, 960×720, 1280×720 o 1920×1080 | Sustituye al destino del 2D y su Z16 |
| Página 0x150 | A8R8G8B8 | 256×256 | Sombra de luchadores (programa 6) y primer paso del brillo |
| 0x170, 0x1F6, 0x1F8 | A8R8G8B8 | 128², 64², 64² | Cadena del brillo |
| Dos copias de la imagen | A8R8G8B8 | El de la imagen | Número de objeto de cada píxel (su alfa); fotograma del que parte un fundido |
| Búfer de pantalla | A8R8G8B8 + Z24S8 propio | 1280×720 por defecto, hasta 1920×1080 | La imagen y, encima, el HUD a su tamaño (abajo) |

- **Tamaño de la imagen (`scene_height`).** 448 (por defecto) es el del GS, comparable con el software. A 576 o 720 la dibuja con
  esas líneas y la forma de la pantalla (1280×720 en 16:9, 960×720 en 4:3). Solo cambian el visor y el recorte: nada se desplaza
  7/16 de píxel (`large`) y el 2D se queda dentro de su recorte, como en el HUD. Las páginas de trabajo siguen al tamaño de la PS2 y
  leen una imagen reducida a 512×448 (`AT_SMALL`): la regla del PC (`GLOW_NATIVE`), sin la cual el brillo parpadea. El contorno mide
  un píxel de PS2. 14 MB de vídeo y cuatro veces los píxeles. `test_scene_ab=1` alterna 448 y 720 en cada tramo del registro.
- **Escena de 960×720 en pantalla ancha.** Con `scene_height=720` y `scene_width=960` se dibuja un 25 % menos de píxeles de escena.
  Se usan las primeras 960 columnas de la imagen, sus dos copias y la profundidad. Las filas conservan el paso de 1280 para cambiar
  desde el panel con los mismos mosaicos. Si se activan los bordes suaves, se suaviza a 960×720 antes de ampliar a 1280×720 y dibujar
  el HUD. `scene_width=1280` (por defecto) recupera el ancho completo. Automática conserva sus tres tamaños.
- **720 con ancho automático.** Con `scene_height=720` y `scene_width=0` la escena parte a 1280 y `Wide_Step` (`ps3auto.h`) la angosta, de a 80
  columnas y hasta 960, cuando el chip pasa de 32 ms en dos de tres pasos. Vuelve a ensanchar cuando lleva un rato con holgura. El cambio
  de ancho no pierde la imagen intermedia. El registro anota cada cambio («ancho automatico») y el ancho medio. `test_size_turn=N` recorre los anchos.
- **Escena opcional de 1920×1080.** Se elige en «Resolución de la escena» del panel y cambia en marcha, sin reiniciar: `Port_Ps3VideoSetMode`
  pone la salida HDMI a 1080p al entrar y a 720p al salir, entre dos imágenes. Espera un segundo con la opción quieta, para que el televisor no
  cambie de modo al pasar por ella. Las cuatro pantallas y las superficies de 1080 se reservan al arrancar; si no caben o el televisor rechaza el
  modo, el panel dice por qué y sigue a 720. Guarda `video_mode=2` y `scene_height=1080` para el próximo arranque. Automática usa 448, 576 y 720 líneas.
- **HUD nítido.** Con la marca 0x70 (`BtlGame_Draw`) la imagen se amplía ya al búfer de pantalla y lo que falta del
  fotograma (HUD, pausa, textos, fundidos) se dibuja allí: los mismos dibujos, con otro destino. Vale porque nada de eso lee la
  imagen ni la profundidad: solo el color y el alfa que escribe él mismo, y la máscara de las barras va en la plantilla propia.
  Las coordenadas de cada pieza se quedan dentro de su recorte de la hoja (`keep_inside`), como `packed2d` en el PC. El
  fundido copia entonces el búfer de pantalla, no la imagen. `hud_720p=0` lo dibuja en la imagen, como antes;
  `test_rsx3d_pair` también, para poder comparar. Las capturas con el HUD salen al tamaño de la salida de video.
- Cada destino guarda la generación de su página: así se sabe si una textura que apunta a esa dirección es el destino o datos
  subidos después. Cambiar de destino vacía la caché de texturas.

## 3. Profundidad

- El GS guarda enteros y "más cerca" es mayor: prueba `GEQUAL`/`GREATER`, borrado a 0. Z24S8 guarda también enteros de 24
  bits, así que **no hace falta escribir profundidad en el programa de fragmentos**, que apagaría el descarte temprano.
- Ventana: `scale.z = 1`, `offset.z = 0` (los shaders dan z en 0..w). `rsxSetZMinMaxControl(0, 1, 0)`: no recorta por cerca ni lejos.
- **Sesgo.** Si el RSX trunca al guardar, `bias = 0` da el entero del GS; si redondea, `bias = -0,5`. Es la constante
  `offset.z`. Al arrancar se dibuja un cuadro a z = n + 0,75, se lee el búfer y se elige; sale en el registro como
  `rsx3d: depth …`. **[consola]**: RPCS3 guarda la profundidad en coma flotante y no la escribe en memoria (lee 0).
- **Precisión.** Error medido con `check.py`: hasta 2,9 pasos de 2^24. Las capas de un luchador empatan porque comparten programa y
  constantes de posición: no separarlas. Las primitivas del GS llevan 2 pasos de ventaja, como en el PC (`Z_LEAD`).

## 4. Vértices

- Los tres programas comparten disposición: posición en ATTR0, normal o color en ATTR2, ST en ATTR8. Programas 0 y 4: 48
  bytes (0, 16, 32). Programa 6: 64 bytes, color en 32. `vu.mem` ya está en palabras nativas: `memcpy` directo al anillo.
- **Tiras directas**, sin índices. Con marcas de "no dibujar" (programas 6 y 7) la tira se parte. Anillo de dos mitades para lo nuevo.

### Modelos que se quedan (`gs_vu1.c`, `GsVu1_Mesh`)

La geometría de un modelo es un bloque de su archivo que la lista llama (CALL); los huesos van en constantes. El bloque se
recorre una vez: sus vértices se quedan en memoria de vídeo (24 MB), las tiras seguidas con la misma textura se unen con
triángulos sin superficie y de las cabeceras se guardan los registros. Van así el escenario (programa 399) y los luchadores
(127, 124, 99 y 101). La sombra del suelo (451) cambia en cada imagen; 94 y 104 siguen por el camino de siempre.

**Cuándo deja de valer.** Nada en el juego escribe en un modelo, pero su memoria se reutiliza. Un bloque se suma entero si
la lista anterior no lo tenía o si se cargó un archivo desde entonces (`gLeLoads`); los demás, por turnos, todos en 16 listas.
Uno que cambie en su turno (escrito en uso) deja de ser modelo, y el registro lo cuenta («cambiados sin carga»: debe ser 0; no ve uno
que dure menos de 16 listas). `meshes=0` los quita. **[medido]** 81 peleas con todos los personajes y escenarios: ningún cambio sin
ver. Las dos capas de un luchador van por tramos: donde dos tiras empatan en profundidad cambia algún píxel (5 de 726 imágenes).

**Estado recordado** (`state_get`): se guardan hasta 128 estados, distinguiendo también las dos vistas y las páginas de trabajo.
Valen mientras coincidan los registros del GS, el destino de la escena y la generación. Una subida, una página que se empieza
a dibujar, el HUD, el contorno o un fotograma nuevo cambian la generación. También se guardan descartes cuyo único efecto
pendiente es invalidar una página de trabajo. `rsx_state_reuse=0` recupera la selección anterior de ranuras y recalcula esos
descartes. «Estados calculados» cuenta las veces que se vuelve a preparar o descartar una primitiva.
**Subidas aplazadas** (`gs_core.c`, `sBlkNew`): los bytes se colocan cuando algo los lee o al acabar la lista.

## 5. Shaders (hechos en 3.2)

`port/ps3/shaders/scene_shaders.h`. Medidos en el binario que produce `cgcomp`: instrucciones / registros
(límite de vértices: 512 / 48, y 468 constantes, de las que usan 32): `vu0` 51 / 4, `vu4` 15 / 2, `vu6` 20 / 2, `gs` 7 / 0.
De fragmentos: `gs` 10 / 3 con una lectura de textura, `table` 5 / 2 con dos, `edge` y `edge_glow` 34 / 4 con diez; `smooth`, 59 / 4 con nueve; `short` y `solid`, 4 / 2, dan lo
mismo que `gs` bit a bit (`check.py`) cuando la textura modula o no tiene alfa y nada se suma: casi siempre.

- Constantes 0..23 = primeros 24 cuádruples de la memoria de VU1, solo si cambian. 24..30 = estado del dibujo (`scene.cgh`).
- **Ninguna constante de fragmentos**: en el RSX viven dentro del código. La función de textura (TFX/TCC) llega por
  interpoladores. Tampoco `{literales}`: `cgcomp -a` los quita sin avisar (el contorno salía al revés); `check.py` lo ve.
- El color va en TEXCOORD1 con 1,0 = 0x80, porque COLOR satura en 1,0 (mismo motivo que en `menu2d`).

## 6. Texturas

Siempre sueltas, no en atlas: escenarios y luchadores usan repetición (`CLAMP`) y filtrado. 64 MB y 1024 ranuras. **[medido]** 668
texturas distintas en una pelea de 1 200 fotogramas, 0 expulsiones. Ninguna se sobrescribe hasta que el RSX acaba el fotograma que la usa.
Si cambia el contenido de una textura, se guarda la versión anterior durante 30 pasos desde su último uso mientras haya espacio.
La reserva sigue siendo la misma. `rsx_tex_keep=0` recupera el reciclaje a los dos pasos para comparar. Con `test_console_log=1`,
«texturas RSX» cuenta por tramo las decodificaciones, cuántas repiten contenido ya decodificado en menos de 30 pasos, el tiempo
del peor paso, las expulsiones de la reserva y las veces que no hubo sitio. El conteo de repeticiones puede perder alguna
si dos texturas coinciden en la misma entrada del historial. Entre paréntesis separa las que ya se habían hecho,
las que solo cambiaron de colores y las que cambiaron de dibujo en el mismo sitio.

## 7. Estado del GS en el RSX

| GS | RSX |
|---|---|
| `ALPHA` (A−B)·C+D | Tabla de `blend_key`: factores {0, 1, C, 1−C} y ecuación ADD / SUBTRACT / REVERSE_SUBTRACT; alfa ONE, ZERO |
| C = As, Ad, FIX | SRC_ALPHA, DST_ALPHA, CONSTANT_ALPHA (`rsxSetBlendColor`) |
| As > 0x80 | `stsel.w = 1`: el shader multiplica por el alfa y el factor de origen es ONE |
| `TEST.ATE` | `rsxSetAlphaFunc` con referencia (AREF − 0,5)·255/128. Solo AFAIL = KEEP, como el PC. **[medido]** |
| `FRAME.FBMSK` | `rsxSetColorMask` por canal completo. Máscaras parciales: contar y omitir |
| `TEST.DATE`, `FBA` | **Bit 0 de la plantilla** = bit 7 del alfa, como en Vita. **[medido]** |

Resuelve también la sombra plana: DATE + FBA oscurece cada píxel una vez. Límite: el bit es por dibujo cuando el alfa varía dentro del triángulo.

## 8. Pases con versión propia

El PC descarta los que dependen de la memoria de la PS2 (`draw_state`) y los sustituye.

| Pase | En el RSX |
|---|---|
| Tablas por profundidad (niebla, brillo, desenfoque) | `table.fp`: Z24S8 leído como A8R8G8B8 indexa 256×1. **[consola]** |
| Tablas por número de objeto (tinte, máscara del brillo) | `table.fp` sobre la copia de la imagen |
| Contorno | `edge.fp`: compara el número con los cuatro vecinos y resta 0x64 a la imagen |
| Brillo y desenfoque | Cadena 0x150 → 0x170 → 0x1F6 ↔ 0x1F8 con sprites normales; bordes con `CLAMP_TO_EDGE` |
| Sombra en el suelo | Silueta en 0x150, leída como textura por `vu6` con DATE + FBA |
| Luchador pegado a la cámara (`GfxAlphaKey`) | Solo escribe su número, 0xF4 a 0xFE, y el tinte lo colorea. Por encima de 0x80 no cabe: se escribe un byte impar, que ningún otro número usa, y `table_get` lo deshace |
| Fundido entre planos | `GsGpu_Snapshot` copia la imagen, sin su alfa; el juego recibe negro y su sprite dibuja la copia |

Son del juego: el filo recto de explosiones y polvo contra el suelo y los triángulos verdes, el muro del escenario (`EftBound_*`).

## 9. Medir, y el tiempo del chip

`test_console_log=1` escribe por tramo de pelea las partes del dibujo. `test_demo=1,test_bench=N`: dos peleas de N pasos, siempre iguales.
`test_song=N` les cambia la canción (0x10B16 + N; en el disco latino la 21 pesa 28 MB).
**«chip por imagen»**: µs del RSX y miles de píxeles que pasan la prueba de profundidad, por parte de las órdenes, en un paso de cada
cuatro. «Intermedia» incluye toda la repetición de órdenes cuando la hay. «Sin ordenes» es la espera al PPU.
Cada resumen incluye los identificadores de los personajes y escenario, las intermedias de los pasos dibujados y sus omisiones, los ms
de la principal y del par, y el peor segundo con la sección que más subió y las acciones de su paso más lento.
En RPCS3 valen los píxeles, no los tiempos: **[medido]** una pelea pintaba 12-13
millones por imagen. De ellos, 4,1 no se veían: nueve capas negras a pantalla completa que solo fijan el alfa (tres bajo el HUD, a
1280×720); y unos 0,7 eran de humo sin alfa. RPCS3 cuenta también los borrados.

| Ajuste | Qué hace | Por defecto | Respaldo |
|---|---|---|---|
| `rsx_clear` | Esas capas y el borrado, con la orden de borrar (`flat`); lo que no tiene alfa no se dibuja; lo de abajo | 1 | menos píxeles |
| `rsx_short` | Los programas `short` y `solid` | 1 | 4 instrucciones en vez de 10 |
| `rsx_swizzle` | Texturas en el orden del RSX (`rsx_swizzle.h`), todas potencia de dos | 1 | NVIDIA, Mesa (nv40) |
| `rsx_halves` | Las texturas del escenario sin transparencia, también a 1/2, 1/4 y 1/8 para lo que se ve lejos (`halves`) | 1 | sin medir; cambia algo el fondo |
| `rsx_low` | A 576 y 720, el humo de una pelea en un lienzo de 512×448 que luego se pone encima (`low_takes`) | 1 | sin medir; el humo cambia algo |
| `rsx_low_from` | Desde cuánto humo se usa ese lienzo cuando la intermedia lo comparte, en décimas de imagen de 512×448 (antes 30) | 20 | sin medir en consola |
| `rsx_edge_glow` | El contorno y la máscara del brillo de objetos en una pasada | 1 | una pasada menos cuando se juntan |
| `rsx_share_fx` | La imagen intermedia reutiliza las páginas de brillo y desenfoque del paso | 1 | 896 KiB de vídeo si hay espacio |
| `rsx_picture_tiles` | Conserva el muestreo hasta el borde en las piezas que forman el aviso de copyright y los fondos de menú | 1 | — |
| `rsx_fast_smooth` | Bordes suaves en media precisión y con el verde como brillo (`smooth2.fp`) | 1 | 51 instrucciones en vez de 59, y la mitad de ancho; sin medir en consola |
| `rsx_fast_edge` | Contorno en media precisión (`edge2.fp`, `edge_glow2.fp`); misma imagen | 1 | sin medir en consola |
| `rsx_share_low` | La imagen intermedia usa el humo reducido que ya se dibujó para el paso (`low_begin`) | 1 | en la intermedia, el hueco del humo tras un luchador queda donde está en el paso |
| `rsx_low_more` | Con `rsx_low` a 720: hasta cinco lienzos reducidos por imagen en vez de dos (los nuevos usan las superficies de 576, libres a 720), porque lo que oscurece entre dos capas de luz corta cada uno. La capa que multiplicaría por más de 1 no se dibuja: el chip no lo hace y no cambiaba el color | 1 | un rayo en dividida deja de pintarse a tamaño completo; cada lienzo de más cuesta una copia de profundidad, un borrado y una mezcla |
| `rsx_copy_alpha` | Con un aura grande hay una lente que copia la escena, y esa copia ya no cuenta como lectura del alfa: el humo sigue en el lienzo reducido (`picture_copy`, `alpha_read`). Mientras dura, la intermedia dibuja su propio humo | 1 | RPCS3, cargando el aura a 1280×720: de 21-26 pantallas de 512×448 a tamaño completo por paso a 7,5-8,1; sin medir en consola |
| `rsx_tex_blocks` | Una textura con paleta más chica que una página se reconoce por sus propios bloques de 256 bytes (`Gs_SmallHash`) y no por la página entera, que cambia cada vez que el juego manda otra al lado | 1 | RPCS3, escenario 14: de 6 685 texturas rehechas a 4 118 en 50 s; `port/tests/ps3upload`; sin medir en consola |
| `rsx_one_scale` | A 960×720, suavizar y ensanchar en una sola pasada (`out_begin`) | 1 | una pasada menos por imagen |
| `rsx_skip_z` | Sin prueba de profundidad donde todo la pasa; misma imagen | 1 | sin medir en consola |
| `fps60_fit` | Con `fps60`, el tiempo del chip decide si el paso siguiente lleva intermedia (`video_fits`): cabe si su propia imagen más lo que tarda la intermedia, medido aparte, no pasa de 33,3 ms | 1 | simulado con los tiempos del registro 016: 46,3 → 55,0 y 35,5 → 54,2 imágenes por segundo |
| `rsx_gohan_bg` | Alarga el fondo del ataque definitivo de Gohan adolescente, que en 16:9 no llegaba al borde derecho | 1 | RPCS3: solo cambia la franja que faltaba |
| `tbo_smooth` | Los dibujos y las letras de los menús en línea, promediados al achicarlos (`picture.fp`) | 1 | RPCS3 a 720 y 1080 |
| `rsx_tile` | Imagen, profundidad y pantalla en `gcmBindTile`, desde el arranque | 1 | **[consola]** 20,0 → 14,7 ms |
| `smooth_edges` | FXAA a la imagen acabada, píxel a píxel y antes de ampliarla (`smooth.fp`, 59 instrucciones) | 0 | sin medir |

**Contorno y máscara.** El brillo y el humo van entre el contorno y el suavizado. Cuando la máscara del brillo sigue al contorno,
la lectura central del contorno da también la máscara. Si los números de objeto siguen en el alfa de la imagen, `edge_glow.fp`
escribe los cuatro canales en la copia libre y se intercambian las dos superficies. Si ya se copiaron para un tinte, `edge.fp`
lee esa copia, resta el contorno por mezcla y reemplaza el alfa en la imagen. En ambos casos se ahorra una lectura y una escritura
de la escena por imagen, incluida la intermedia. `rsx_edge_glow=0` recupera las dos pasadas para comparar.
El registro cuenta los pasos con «contorno y mascara juntos». La pasada que se ahorra figuraba en «niebla».

**Brillo y desenfoque a 60.** El RSX dibuja primero la imagen completa y después la intermedia. Entre las marcas
`0x20` y `0x21`, cada brillo y el desenfoque por distancia tienen su propio destino de 256×256 para la página
`0x150`. El desenfoque por distancia lee solo las 224 filas que escribió. Entre `0x71` y `0x21`, el desenfoque por movimiento
guarda la página `0x170` de cada vista en un destino distinto de 128×128. Así las sombras y los efectos siguientes pueden
volver a usar las páginas originales. En la copia de las órdenes se saltan las pasadas de preparación, incluida la reducción
a 512×448 cuando corresponde. Cada imagen aplica sus propias mezclas sobre la escena. El registro cuenta esas pasadas en
«pasadas compartidas con la intermedia». Con `rsx_share_fx=0` o si falta memoria, se repite la cadena completa.

**[consola]**, prueba 5, tramos de 10 s de una pelea entera a 448 (la cámara cambia el coste): nada, 20,0 ms por imagen; `rsx_tile` 14,7;
`rsx_clear` 15,9; `rsx_short` 19,5; `rsx_swizzle` 19,8; todas, 11,2 (tramo con un 13 % menos de dibujos). La profundidad comprimida (14,6-15,6)
y `gcmBindZcull` (20,0) no ganaban nada y se quitaron: en esa prueba faltó un recuadro del muro del escenario, y zcull descarta por
cuadros de 64 píxeles (sospecha, sin confirmar). Los mosaicos no se cambian en marcha: la pantalla estaría leyendo una imagen colocada
de la otra forma, lo que explicaría los desgarros que se vieron.

**Relleno que no se ve** (`clear_known`, `followed`, `trim`). Una pelea borraba el alfa o la plantilla de toda la imagen hasta seis
veces, y tres la de la pantalla. Se sigue lo que se sabe de los dos: el borrado que deja lo que ya había no se manda, y al que otro pisa
entero sin que nadie lo lea se le quita la máscara en el anillo, antes de que el chip lo reciba. Del HUD no se dibuja lo que
no tiene alfa (1,2 de sus 1,5 millones de píxeles). El humo grande se recorta al octógono donde su textura tiene algo. En RPCS3, con
`rsx_halves=0`, 122 imágenes de combate a 448, 576 y 720, 61 de dividida y 43 intermedias salen idénticas. El fundido entre planos leía
ese alfa en su copia de la pantalla; ahora toma el de `TEXA`, como el GS (42 iguales salvo redondeo). Cuánto gana la consola, sin medir.

**Sin resolver.** En RPCS3, con `test_size_turn=0`, algunas pasadas salen enteras con el brillo quemado o con el fundido entre planos mal:
5 de unas 60 con esto, ninguna de unas 14 con la versión anterior. La misma compilación sale bien en las demás. No se sabe si es de RPCS3.

`test_rsx_ab=1`: cada 10 s, con y sin `smooth_edges`. `test_rsx_ab=2`: sin texturas, sin mezcla o con un píxel por dibujo (se ve mal): qué
frena al chip. Si algo lee el alfa que no se escribió, 300 imágenes se dibujan con todo («alpha»).

**Panel** (`ps3panel.c`): L3 y R3 a la vez lo abren sobre el juego. Cambia en marcha, entre dos imágenes, `fps60`, `scene_height`
y `scene_width` (448 líneas, 576 líneas, 960×720, 1280×720, 1920×1080 o automática), `smooth_edges`, el resplandor, los desenfoques y la neblina (`fx_off`, los mismos bits que en PC) y un medidor (`meter`). Al
cerrarse guarda en `bt3_settings.txt`. △ guarda una foto del juego en `BT3_REGISTRO` (`foto_NN.bmp`). Cada cambio abre un tramo nuevo en el registro, que dice con qué se dibujó.

**Medidor.** Pausa una pelea y elige «Medir esta escena (1 minuto)». La fila solo sale con `test_console_log=1`. Cada caso espera siete pasos y junta 30 medidas del chip. El que no las da en
6 s o no toma su ajuste se anota como omitido; solo la primera referencia es indispensable.
El registro trae los ms por sección, las tres referencias y el ahorro por imagen principal. El panel muestra si el par cabe en 33,3 ms en cada tamaño.
○ cancela. Al salir se recuperan los ajustes del dueño sin escribir los ajustes medidos. El texto de avance va en el HUD durante la medida.
`test_measure=N` congela el paso N del reloj en una pelea de prueba sin mando, en la dividida con `test_bench`. Los BMP
`frame_*_medidor_antes.bmp` y `frame_*_medidor_despues.bmp` permiten verificar la restauración en RPCS3.

**Tamaño automático** (`scene_height=0`, `ps3auto.h`). Al cambiar de tamaño deja pasar nueve medidas tras una subida y cinco tras una bajada.
Después actualiza lo que cuesta el nuevo tamaño con la primera medida que cabe en 30 ms. Baja un escalón cuando tres de los últimos cuatro pasos superan 30 ms.
Al volver a automático desde un tamaño fijo, descarta las medidas que quedan pendientes y aplica la espera si cambia de tamaño.
Sube tras 1,5 s si el coste medio estimado del tamaño siguiente es menor a 25 ms. Tras una subida en vano espera el doble.
Con `fps60`, usa el tiempo de las dos imágenes o duplica el de la imagen que se dibujó sola en el paso medido.
`rsx_auto_stable=0` vuelve al cálculo anterior para comparar. Cada tamaño tiene su memoria y sus mosaicos, así que cambiar no hace esperar al chip.
A tamaño de pantalla, `smooth_edges` suaviza al copiar a la pantalla en una sola pasada.

## 10. Memoria de vídeo (256 MB)

Pantalla 4 × 8 MB (1080p, siempre reservadas; dos son de `fps60`) y su plantilla 8 MB (cabe 1080p), imagen y profundidad 2 MB, copias y páginas de trabajo 2,4 MB, vértices
38 MB (24 de los modelos), texturas 64 MB, 2D 69 MB: unos 198 de los 249 que da el sistema. La escena a 720 pide otros 15 y la de 576, 9, siempre reservados: se cambia en marcha.

## 11. Riesgos

- **RPCS3 pierde franjas finas** junto a los bordes del escenario, porque junta y reordena dibujos. **[medido]** Con el mismo EBOOT
  difieren 131 de 361 capturas; con `Disable FIFO Reordering: true` (en una copia de su configuración, `run.ps1 -Config`), ninguna.
- La primera vez que corre un EBOOT, RPCS3 omite dibujos: comparar desde la segunda.
- `cgcomp` quita la corrección de perspectiva a un `MUL` que lee un interpolador (sale dividido por w): `check.py` lo busca.
- librsx escribe en la posición vieja al acabarse un fragmento de 32 KB de órdenes: `ps3video.c` usa el búfer en una pieza.
