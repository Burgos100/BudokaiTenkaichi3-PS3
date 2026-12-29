# Online en PS3

Menú, partida rápida y sala con código del port de PC, sobre `net.c`, `net_lobby.c` y `net_match.c` (comunes con el PC). Aquí va solo lo que cambia.

## Cómo funciona

- Por la red viajan los **botones**. Las dos consolas calculan la misma pelea y comparan un número de control en cada paso.
- Los paquetes van directo entre los jugadores. El servicio de partidas (`port/matchmaking/`) solo los presenta.
- **Siempre a 114 %**, sin opción de cambiarlo. Modo, tipo de combate y tiempo los pone el dueño de la sala.
- **Sin rollback:** no cabe en la memoria de la consola. Si un botón no llega, las dos esperan.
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

La PS3 **no usa el del port de PC**, que es de su autor. Sin uno propio configurado, el menú avisa que no pudo contactar el servicio.
La dirección va en `MATCH_URL_DEFAULT` (`net_match.c`); `match_url=` en `bt3_settings.txt` la reemplaza para probar.

Para montarlo (plan gratis de Cloudflare, `wrangler.toml` ya está):

```
cd port/matchmaking
npx wrangler login
npx wrangler d1 create bt3-ps3-rooms
npx wrangler d1 execute bt3-ps3-rooms --remote --file schema.sql
npx wrangler deploy
```

El identificador que muestra `d1 create` va en `database_id`. Sin retransmisor (TURN, opcional) algunas parejas con routers estrictos no van
a poder conectarse.

## Qué está probado

Con dos RPCS3 en el mismo PC y `worker.js` corriendo local: partida rápida (buscar, emparejar, pelear, salir, volver al menú) y sala con
código (abrir, unirse, pelear hasta el final con el mismo ganador en las dos, volver a la sala y empezar otra pelea). Nada probado en consola,
ni por internet, ni con espectadores, equipos o torneos.

**Por mirar en consola:** en 4 de unos 50 arranques de RPCS3 el fondo del menú salió negro o muy oscuro hasta la primera pelea, siempre recién
compilado. El fondo salía con los vértices de otro dibujo de pantalla completa; no se encontró la causa y no se repitió con un registro puesto.
