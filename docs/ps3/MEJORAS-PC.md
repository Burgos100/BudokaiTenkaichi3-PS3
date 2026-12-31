# Mejoras del port de PC en PS3

La referencia es `main` en `d446037`. El inventario recorre las pestañas de `port/src/gs/ui.cpp`, el README y las notas de `docs/port/README.md`. Las pruebas visuales de RPCS3 sirven para comparar el dibujo. El rendimiento y la memoria libre del juego se confirman con un registro de la PS3 Slim.

| Pestaña o función | Mejora de PC | Estado en PS3 | Detalle |
| --- | --- | --- | --- |
| Vídeo | Resolución interna | Ya estaba | El panel de PS3 ofrece 448, 576, 720 y 1080 líneas, además de modos automáticos. El escalado 1× a 8× es propio del PC. |
| Vídeo | Vista ancha de pelea | Ya estaba | `widescreen` distingue 4:3, vista ancha real y estirada. La salida de PS3 toma el modo de vídeo de la consola. |
| Vídeo | Relaciones 16:10, 21:9, 32:9 y tamaño de ventana | No aplica en PS3 | Son tamaños de la ventana o monitor del PC. PS3 trabaja con sus modos de salida de consola. |
| Vídeo | Filtro 2D nítido o suave (`smooth_2d`) | Falta | Agregar la opción en el muestreo de las texturas 2D y revisar por separado HUD, menús, texto, vídeo y páginas de efectos. El suavizado de bordes del panel es otro ajuste. |
| Vídeo | Pantalla completa, F11 y elegir monitor | No aplica en PS3 | La consola presenta en pantalla completa y el modo de salida se elige desde el sistema o panel de PS3. |
| Vídeo | V-sync | Ya estaba | El paso al siguiente búfer de pantalla de PS3 se sincroniza con la salida de vídeo. El interruptor de la ventana de PC es propio de su presentación. |
| Vídeo | Saltar imágenes (`frame_skip`) | Ya estaba | Se lee de los ajustes de PS3 y queda encendido por defecto. |
| Vídeo | Poco retraso del mando (`late_input`) | Ya estaba | La espera se traslada a la siguiente lectura del mando cuando se enciende en el archivo. Falta una prueba de latencia en la Slim y la entrada del panel. |
| Vídeo | Dibujo en otro núcleo (`draw_thread`) | Ya estaba | PS3 separa dibujo y lógica en dos hilos y usa el ajuste en su archivo. |
| Vídeo | Vulkan, OpenGL y fallback | No aplica en PS3 | PS3 usa RSX y conserva el rasterizador de software como respaldo. |
| Vídeo | Movimiento suave 60, 120 o 240 | Ya estaba | PS3 ofrece `fps60`, también en dividida. 120 y 240 quedan fuera de los modos HDMI de la consola. |
| Vídeo | Escala de la ventana de ajustes | No aplica en PS3 | El panel usa coordenadas fijas que se escalan con la salida. |
| Vídeo | Medidor de imágenes por segundo | Ya estaba | El panel de PS3 incluye fps, tiempo del chip y tamaño de escena. Ping, esperas y rollbacks pertenecen al online. |
| Vídeo | Paquetes de texturas PCSX2 (`texture_pack`) | Falta | El lector PC usa xxHash, PNG y DDS. Su caché predeterminada es de 1 GiB y el registro de dos peleas en PC llegó a 289 MB. Habría que limitar caché y tamaño por textura, volver a usar la cola de lectura y agregar reemplazos al caché del RSX. Una textura RGBA de 1024² ocupa 4 MiB antes de sus mipmaps. |
| Efectos | Contorno, silueta, tinte por profundidad, resplandor, desenfoque lejano, desenfoque de movimiento y neblina | Ya estaba | Las siete entradas del panel corresponden a los bits 1 a 64 de `fx_off`. |
| Efectos | Menos clima (`fx_off`, bit 128) | Adaptada ahora | «Clima completo» en Efectos. Apagado, se dibuja la mitad de las partículas, como en el PC. |
| Efectos | Intensidad de resplandor y destello (`glow`, `glare`) | Adaptada ahora | «Brillo de luchadores» y «Brillo del cielo» en Imagen, de 0 a 200 %. Se aplican en la pasada que suma la página a la imagen (`glow_strength` en `gs_rsx3d.c`). Parten en 100 %, lo de la consola; el PC parte en 60 %. |
| Efectos | Desenfoque lejano nítido (`sharp_blur`) | No aplica en PS3 | El PC muestrea esas páginas a su resolución interna. En la PS3 siempre están al tamaño de la consola original, que es el modo apagado del PC. Hacerlas más grandes costaría chip justo donde falta. |
| Audio | Música, efectos, voces y sonidos del escenario (0–200 %) | Adaptada ahora | Pestaña Sonido, de 10 en 10. Se oye al momento. |
| Audio | Música sigue la velocidad (`music_follows_speed`) | Adaptada ahora | Ya se leía del archivo. Ahora está en Sonido. |
| Interfaz | Idioma y selector al arranque | Parcial | Español con `DATA/PZS3ES1.AFS`, hecho desde el disco europeo (tarea 25); se apaga en el panel. Sin otros idiomas ni selector al arranque. |
| Interfaz | Fuente de menús, anuncios y HUD de pelea, diálogo y subtítulos | Falta | `menu_text.c` usa `imstb_truetype.h`, sin SDL_ttf. Sus cuatro objetos de menú suman cerca de 0,58 MiB en `.bss` en la referencia. La caché dinámica de filas de PC permite 24 MiB, por encima de los ~14 MB libres en pelea de la Slim. Habría que poner un límite menor, medir el pico al rasterizar y conectar las sustituciones a la subida de texturas. |
| Interfaz | Tres estilos de HUD (`hud_layout`) | Adaptada ahora | «Barras de pelea» en Imagen: en los bordes, con barras largas o al centro como en 4:3. |
| Interfaz | Menús anchos reales | Ya estaba | PS3 usa los marcadores compartidos con PC y ajusta posiciones de la página en `gs_core.c`. |
| Interfaz | Menús 4:3 y estirados (`menus_43`, `menus_wide`) | Adaptada ahora | «Menús» en Imagen. En 4:3 la escena se angosta al mostrarla y los costados quedan en negro. |
| Interfaz | Barras laterales negras | Ya estaba | En salida ancha quedan bandas negras cuando el rectángulo del juego es más angosto. |
| Interfaz | Borde decorativo, retratos y fuentes de nombre y forma (`side_bars`) | Falta | Requiere dibujar el marco, retratos y texto del panel de luchadores en la salida del RSX, con espacio para sus texturas y sin invadir el HUD. |
| Interfaz | Imágenes propias de las barras | Falta | Depende del borde decorativo y de una ruta con lectura de imágenes y límites de memoria. |
| Controles | Dos mandos de PS3, asignación a jugador y botones sensibles a presión | Ya estaba | `ps3pad.c` lee dos puertos de mando y transmite sus bytes al juego. |
| Controles | Teclado, teclas de acceso rápido y detectar dispositivos SDL | No aplica en PS3 | Las entradas de escritorio y la ventana de PC se reemplazan por libpad y el panel L3+R3. |
| Controles | Cambiar botones por jugador, restaurar y cambiar puerto | Falta | El juego ya permite cambiar los botones en sus propias opciones. Faltaría traducir también la presión de cada botón. |
| Controles | Zona muerta de cada stick por jugador y vista de los sticks | Adaptada ahora | Pestaña Mandos, por palanca y por jugador, de 5 en 5. «Original» deja los bytes como llegan. Usa el mismo código del PC (`pad_rules.h`). Falta la vista de los sticks en pantalla. |
| Controles | Vibración | Adaptada ahora | Ya vibraba. Ahora la fuerza se elige por jugador en Mandos y en 0 % se apaga. |
| Controles | Cuadrado en choques y peso por pulsación (`clash_square`, `clash_square_x`) | Adaptada ahora | Pestaña Mandos. Usa el mismo código del PC (`pad_rules.h`). |
| Juego | Velocidad personal (50–200 %) | Adaptada ahora | Ya se leía del archivo. Ahora está en Juego, de 2 en 2. |
| Juego | Desbloquear todo | Adaptada ahora | Pestaña Juego, con una segunda pulsación para confirmar y el aviso de que vacía los récords. |
| Arranque | Saltar logos, vídeo de entrada y copyright | Adaptada ahora | Ya se leían del archivo. Ahora están en Juego. |
| Arranque | Guardado rápido (`save_quick`) | Adaptada ahora | Ya estaba encendido. Ahora se puede apagar en Juego. |
| General | Ventana de ajustes y navegación con mando | Ya estaba | En PS3 se abre con L3+R3 y se cambian las pestañas con L1 y R1. |
| General | Salir con confirmación, esconder puntero | No aplica en PS3 | La salida se pide en el menú del sistema y el juego no muestra el puntero del PC. |
| General | Aviso de guardado de la ventana del PC | Falta | El guardado funciona. El aviso propio del port requeriría un dibujo del panel en `Port_UiSaving`. |
| General | Actualizador, notas de versión y página de descarga | No aplica en PS3 | El actualizador de escritorio instala un ejecutable de PC. La PS3 se actualiza con su propio paquete. |
| General | Lector de pantalla, habla y braille | No aplica en PS3 | Prism y el lector de escritorio dependen del sistema del PC. Haría falta un lector de consola distinto. |
| General | Guardado y repeticiones del juego | Ya estaba | PS3 usa su carpeta de datos guardados y la lógica del juego. |
| General | Fotos | Ya estaba | Triángulo en el panel guarda un BMP del juego fuera del hilo de dibujo. |
| General | Instalador, extracción de disco y ejecutables por sistema | No aplica en PS3 | Son herramientas de preparación y distribución de escritorio. El flujo de PS3 carga los datos locales con su lanzador. |
| Técnicas | Contra Z y bombardeo | Adaptada ahora | Pestaña Juego, ambas apagadas por defecto y con efecto desde la siguiente pelea. Pruebas big-endian de las dos técnicas y comparación con `main` en [TAREAS-CODEX.md](TAREAS-CODEX.md). |
| Contenido | Escenarios `.unk` externos, nombres y selección al azar | Falta | El búfer habitual es de 7.124.992 bytes (`0x6CB800`). PC permite ampliar a 64 MiB. PS3 necesitaría limitar al búfer habitual, validar archivos y reutilizar carga, conversión endian y etiquetas de selección. |
| Contenido | Música externa `.adx`, `.mp3`, `.wav`, `.flac`, nombres y selección al azar | Falta | Un ADX de 24 kHz estéreo de tres minutos pesa cerca de 4,6 MiB. Los ADX son el candidato más chico por tener decodificador. Para otros formatos faltan la ruta de miniaudio, el flujo de lectura y sus límites, y las entradas del selector. |
| Mods | Lua, ajustes por mod, dibujo, lectura de pelea, cámara y posprocesado | Falta | PC permite 64 MiB de memoria Lua por script y archivos de hasta 4 MiB. PS3 necesitaría un presupuesto menor, también de instrucciones por paso, enganchar estados y cámara y traducir los dibujos al panel. Texturas y posprocesado requieren además memoria de vídeo e integración con RSX. |
| Online | Lobbies, host, unión por código o dirección, partida rápida y regiones | Hecho, salvo por dirección | Probado con dos RPCS3; falta la consola y un servicio de partidas propio (`ONLINE.md`). |
| Online | Rollback, retraso de entrada, reglas, velocidad, cámaras, idioma de voz y nombres por jugador | En parte | Sin rollback: no cabe en la memoria. Velocidad fija en 114 %. |
| Online | Espectadores, revancha y torneos | En parte | Volver a la sala y pelear de nuevo, probado. Espectadores y torneos están en el programa, sin probar. |
| Online | Diagnóstico y salida por desincronización, aviso de versión | En el programa | Sin probar. |
| Online | Chat, tamaño, silenciar rival y tecla | En el programa | Sin probar. |
