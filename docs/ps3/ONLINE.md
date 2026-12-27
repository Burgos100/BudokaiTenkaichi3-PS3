# Online en PS3: cómo se construiría

Estudio del 27 de diciembre de 2026. **No hay nada programado.** Lo leído sale de `docs/netplay_notes.md`, `port/src/gs/net*.c` y
`port/matchmaking/`. Va después de la meta de 720p y 60.

## Cómo lo hace el PC

- Por la red solo viajan los **botones**. Los dos juegos calculan la misma pelea y comparan un número de control para saber si siguen iguales.
- Cada uno ve **su propia vista a pantalla completa**, aunque por dentro sea la pelea dividida.
- Los paquetes van directo entre los dos jugadores (UDP). Un servicio en Cloudflare solo los presenta (partida rápida, códigos de sala) y presta
  un retransmisor si el router no deja pasar la conexión directa.
- Si un botón llega tarde, el PC **adivina, vuelve atrás y repite** (rollback). También sabe jugar sin eso, esperando (lockstep).

## Qué sirve en la PS3 y qué no

| Parte | En la PS3 |
|---|---|
| Cálculo de la pelea | Sirve. `BT3_FLOAT=exact` da los mismos resultados que el PC y dos consolas corren el mismo programa |
| Intercambio de botones, retraso automático, control de sincronía (`net.c`) | Sirve. Hay que cambiar unas pocas funciones de SDL (reloj, esperas) y los sockets por los de PSL1GHT |
| Rebobinar | **No cabe.** El PC guarda unos 30 MB por copia y en la consola quedan unos 14 MB libres. Repetir un paso cuesta además unos 8 ms de lógica |
| Volver al estado inicial para empezar la sesión | Tampoco cabe, usa la misma copia. Alternativa: que el programa se abra de nuevo ya como sesión, como hacía el PC de 32 bits |
| Cargas y voces | Tienen que terminar en el mismo paso en las dos consolas. Ese modo (`BT3_SOUND_TICKS`) ya está en la PS3, solo para la pelea de prueba (`test_demo`). Falta usarlo en partida y revisar el cargador propio |
| Servicio de partida rápida | El código sirve, pero habla HTTPS. Falta comprobar si el de la PS3 acepta el certificado de Cloudflare |
| Menú | `port_tbo.c` ya tiene partida rápida, salas y espera. Hoy la PS3 lo deja fuera |

Sin rebobinar, un botón responde con un retraso fijo. Una pelea lee los botones cada 33 ms, así que en red local casi no se nota. Por internet
depende del ping: hasta unos 60 ms debería ser cómodo; con más de 120 ms se sentiría pesado **[supuesto]**.

A favor: con una sola vista el chip dibuja menos que en dividida, así que 60 imágenes por segundo son más fáciles **[supuesto]**.

## Etapas

1. **Pelea sincronizada en red local, PS3 contra PS3.** Dirección escrita en `bt3_settings.txt`, sin menú. Hecho cuando dos copias terminan una
   pelea con el mismo número de control en todos los pasos.
2. **Entrar y salir desde el menú.** Buscar solo en la red local, elegir personaje, pelear, revancha y volver al menú con la partida guardada intacta.
3. **Internet con código de sala.** Dirección pública (STUN), servicio propio en Cloudflare y retransmisor.
4. **Partida rápida.** La cola del servicio y la pantalla de búsqueda del PC.
5. **PS3 contra PC** (opcional). Los paquetes del PC van en el otro orden de bytes, y falta probar una pelea entera igual en ambos.

## Riesgos

- **Una sola diferencia separa las peleas.** Lo que depende del tiempo real (cargas, voces, mando desconectado, pasos sin dibujar) tiene que decidirse
  igual en las dos consolas. Es la parte más larga y se ataca en la etapa 1.
- **El servicio del PC es del autor original.** Usarlo desde este port necesita su permiso, y puede exigir versiones firmadas con su clave. Sin eso,
  hay que montar uno propio con `worker.js`; tiene plan gratis, con límites.
- **Reabrir el programa** desde una carpeta montada con webMAN no está probado.
- **Pruebas.** Se puede empezar con RPCS3 contra la Slim en la misma red. Las etapas 2 a 4 piden dos consolas o un amigo.

El port no pasa por PlayStation Network ni necesita iniciar sesión ahí.
