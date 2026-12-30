# Online en PS3

Menú, partida rápida y sala con código del port de PC, sobre `net.c`, `net_lobby.c` y `net_match.c` (comunes con el PC). Aquí va solo lo que cambia.

## Cómo funciona

- Por la red viajan los **botones**. Las dos consolas calculan la misma pelea y comparan un número de control en cada paso.
- Los paquetes van directo entre los jugadores. El servicio de partidas (`port/matchmaking/`) solo los presenta.
- **Siempre a 114 %**, sin opción de cambiarlo. Modo, tipo de combate y tiempo los pone el dueño de la sala.
- **Sin rollback:** no cabe en la memoria de la consola. Si un botón no llega, las dos esperan.
- **El retraso de los botones** se elige del ping al conectar: lo que demora la ida más un paso (3 pasos, 44 ms, con 40 ms de ping; 10 como máximo).
  El PC usa cuatro pasos menos porque adivina con el rollback; en la consola eso hacía esperar en cada paso.
- Antes de cada sesión el juego guarda su estado en el disco duro (`online_back.tmp`) y parte las dos consolas desde el mismo punto
  (`online_start.tmp`). Al salir vuelve a donde estaba. Pide 60 MB libres.
- La partida guardada del jugador no se toca: la sesión usa `net_session`, vacía.

## Qué cambia frente al PC

| Parte | PS3 |
|---|---|
| Rival | Solo otra PS3: los paquetes van en el orden de bytes de la consola |
| Partida rápida | Busca entre quienes tienen **los mismos datos** (el PC exige los originales). Una ISO traducida se cruza con la misma ISO traducida |
| Sala con código | Los dos necesitan los mismos datos, igual que en el PC |
| Fuera por ahora | Unirse por IP, entrenar mientras busca |
| Dibujos y letras del menú | Van dentro de `EBOOT.BIN.dat`, así la actualización desde el juego los trae |

## El servicio de partidas

La PS3 **no usa el del port de PC**, que es de su autor. Tiene el suyo, en una cuenta de Cloudflare solo para el juego (plan gratis):
`https://bt3-ps3-rooms.matchmaking.workers.dev`. Está en `MATCH_URL_DEFAULT` (`net_match.c`); `match_url=` en `bt3_settings.txt` la reemplaza
para probar.

Para publicar un cambio de `worker.js` (la sesión de esa cuenta está fuera del repositorio, en la carpeta que dice `XDG_CONFIG_HOME`):

```
cd port/matchmaking
XDG_CONFIG_HOME=~/.bt3-ps3/cloudflare npx wrangler deploy
```

En otra cuenta hace falta además `npx wrangler login`, `npx wrangler d1 create bt3-ps3-rooms` (su identificador va en `database_id`) y
`npx wrangler d1 execute bt3-ps3-rooms --remote --file schema.sql`. Una dirección nueva demora varios minutos en tener certificado.

El plan gratis da 100.000 pedidos al día, unas 110 horas de sala abierta entre todos. Si se acaban, el online no responde hasta el día
siguiente. Sin retransmisor (TURN, opcional) algunas parejas con routers estrictos no van a poder conectarse.

## La versión para probar

`bash port/ps3/dev/build.sh beta` deja `port/build/ps3/BT3P00002.pkg` (unos 9 MB), «BT3 Online (beta)»: un programa aparte, que no reemplaza al
juego instalado. Usa los datos y la partida guardada de `BT3P00001`, no se actualiza sola y deja en el registro lo que pasa con la red (sin el
chat). Los dos jugadores necesitan la misma beta y el juego armado con la misma ISO.

**Sin instalar nada** (para un amigo): `port/ps3/beta/` tiene la guía y `PONER MI ISO.bat`, que copia los datos de la ISO de cada uno dentro de
`GAMES/BT3-Online`. Con ellos la carpeta corre sola desde webMAN; sin ellos usa los de `BT3P00001`. El zip que se reparte va sin datos del juego.
La ISO sola y el PKG con los textos en español (`PZS3ES1.AFS`) dan los mismos datos de pelea, así que se emparejan.

Un juego que se cierra mientras busca queda anotado en el servicio hasta 10 minutos (`ROOM_SECONDS`): al que se empareja con él le dice que no se
pudieron conectar, y hay que volver a buscar.

**La primera búsqueda** revisa los datos con los que se calcula una pelea (`plat_fprint.c`) y no busca hasta terminar; es una vez por consola y por ISO.
**[consola]** El búfer de newlib pedía 1 KB por vez al pendrive: 0,9 MB/s, unos 24 minutos para 1.312 MB (estimado; en el registro 026 no alcanzó en
5), y al cerrar se perdía. Ahora pide hasta 128 KB, muestra el porcentaje, guarda el avance cada 100 MB en `fingerprint.bin` y lee solo lo que entra en
la huella: 781 MB con la ISO latina (medido en el PC). En RPCS3, cortado a medias y vuelto a abrir, siguió donde quedó y dio lo mismo, archivo por
archivo. Falta medir cuánto tarda en la consola y si la fecha de `/dev_bdvd` es la misma al volver a montar la ISO: si cambia, revisa de nuevo.

**Un PKG hecho con la ventana trae la revisión lista** (`Port_FpPackage`, el mismo código): `fingerprint.bin` con la hora 1, que la consola cambia por la
de su archivo la primera vez. En RPCS3 buscó partida sin esperar. Si la ventana no puede hacerla, la hace la consola.

**En el registro**, cada 600 pasos (unos 9 s) sale `bt3: net: blank N: ping …`: ping, retraso, espera media por paso, en cuántos pasos no llegaba nada
(`nothing coming`), en cuántos llegaban paquetes sin el botón que faltaba (`still without it`) y la espera más larga. Sirve traer el de las dos consolas.

## Qué está probado

Ping simulado (`BT3_NET_LATENCY`, dos RPCS3): con el retraso de antes, a 40 ms de ping mantenía la velocidad pero esperaba 5 a 13 ms por paso (51,6 imágenes por
segundo) y a 80 ms bajaba a 66 % de velocidad. Con el de ahora va completa en ambos, a 57-60 imágenes. En la consola, que tiene menos tiempo de sobra que
RPCS3, falta medirlo.

**[consola, 30-dic]** Primeras peleas entre dos casas: 4 conexiones, todas directas, ping de 38 a 52 ms, retraso 3, a 114 % y ninguna separada. Con la
espera en 0-1,5 ms por paso, 57 a 62 imágenes por segundo; con 7 ms, 26 a 31, y el chip con tiempo de sobra (14-16 ms de 29): una consola iba con el
reloj adelantado y esperaba a la otra en la mitad de los pasos durante toda la pelea. Ahora la adelantada atrasa el suyo de a 0,2 ms hasta que calzan
(`clock put back` en el registro; `BT3_NET_NOBALANCE=1` lo apaga en las pruebas). Falta medirlo en consola.

Si la pelea se cortaba a la mitad, el menú al que se volvía salía angostado a 4:3, con negro a los lados del cielo: `gPortMenuMode` no volvía con el
estado del juego. Está en `ps3session.c`, cuyas variables sí vuelven.

Con dos RPCS3 en el mismo PC y `worker.js` corriendo local: partida rápida (buscar, emparejar, pelear, salir, volver al menú) y sala con
código (abrir, unirse, pelear hasta el final con el mismo ganador en las dos, volver a la sala y empezar otra pelea). Con el servicio ya
publicado, dos partidas rápidas seguidas y otra entre el juego y el PKG beta, siempre en el mismo PC. También el PKG beta (en español) contra la carpeta con sus propios datos y sin el juego instalado: una pelea, salir
y encontrarse de nuevo, sin separarse. Nada probado con espectadores, equipos o
torneos.

**Por mirar en consola:** en 4 de unos 50 arranques de RPCS3 el fondo del menú salió negro o muy oscuro hasta la primera pelea, siempre recién
compilado. El fondo salía con los vértices de otro dibujo de pantalla completa; no se encontró la causa y no se repitió con un registro puesto.

También en RPCS3, y ya en la 0.1.6: al volver de la demo al título falta un bloque del fondo.
