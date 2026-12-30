# Controles de pelea en PS3

**Verificado** indica que se siguió el código hasta su lectura o efecto. **Deducido** indica un nombre de la jugada o una intención que el código no confirma por sí solo. Los números de condición son los de `BtlInput_TestAction`, no números de botones.

## Qué hace cada botón con el esquema normal

| Botón | Qué se verificó y dónde | Nombre o alcance deducido |
|---|---|---|
| ○ | Condiciones 29–37, 39, 43–44, 49–50, 81, 84, 87, 95–96. `BtlDecide_Main` y el manejador de guardia en `src/battle/btl_act_c.c` cubren guardia alta, media y baja, esquives y reacciones contra ráfagas. L2 + ○ da las habilidades de los espacios 0/1 en `BtlAct_CheckSkillInput`. | Guardia. El nombre de cada desvío depende de la reacción. |
| ✕ | Condiciones 3, 5–7, 20–28, 42, 92–93. `BtlDecide_Main` y los manejadores de `src/battle/btl_act_d.c` lo usan para acelerar y hacer desplazamientos rápidos. Con L2, encola 0x19 sin dirección si hay blanco, o 0x1A con dirección. | Impulso. Los nombres de las variantes pueden cambiar según el texto del juego. |
| □ | Condiciones 38, 52–65, 72–76, 79, 82 y 85. `BtlDecide_Attack` y `src/battle/btl_act_a.c` encadenan golpes, cargas, remates y ataques direccionales. | Golpe. |
| △ | Condiciones 64, 66–71, 77–78, 80, 83, 86, 88–91, 94–95. `BtlDecide_Attack` y `BtlAct_KiBlastHandler` disparan ráfagas simples o cargadas. L2 + △, con neutro/arriba/abajo, pide los espacios 2/3/4 en `BtlAct_CheckTechniqueInput`. | Ráfaga. El espacio 4 corresponde al ataque definitivo. |
| L1 | La condición 46 exige dos pulsaciones en menos de 7 cuadros. `BtlDecide_Main` encola 0x42 si ese grupo está habilitado y hay al menos 5000 de vida. `BtlAct_Action42` gasta esa vida y activa el contacto 0x4B para el ataque de corto alcance, leído en `src/battle/btl_char_hit.c`. La búsqueda del blanco (0x36) se inicia por otra rama de `BtlDecide_Main` cuando se pierde el blanco. | «Onda de emergencia» describe el ataque. El identificador `LOCKON` del código no verifica que L1 fije el blanco. |
| L2 | Condición 19. `BtlDecide_Main` encola 0x37 y el manejador de carga de `src/battle/btl_act_c.c` suma ki. La misma entrada modifica ✕, △ y ○ en `BtlInput_BuildCommands`. | Cargar ki. |
| R1 | Condiciones 8–11 y 14–16. En `BtlDecide_Main` y `src/battle/btl_act_d.c` inicia salto o subida; dos pulsaciones en menos de siete cuadros piden subida rápida. La condición 45 también lee R1 + R2 sostenidos con abajo. | Subir / saltar. |
| R2 | Condiciones 10–14 y 17–18. En `BtlDecide_Main`, `src/battle/btl_act_d.c` y `src/battle/btl_act_e.c` baja o baja rápido; también participa en 45. | Bajar. |
| L3 | Solo aparece en la máscara conjunta L3 + R3 de `BtlInput_BuildMaskTable`. La condición 107 llama a `BtlAct_CheckSwitchInput` y pide 0xF3 cuando el equipo tiene dos integrantes vivos o más y el medidor está lleno. | Cambio de compañero junto con R3. |
| R3 | Condiciones 1, 3 y 6 afectan el movimiento. Pulsar y soltar en menos de 13 cuadros activa 99–103. `BtlAct_CheckTransformInput` elige la forma por dirección de movimiento o usa la forma por defecto. Sostener hasta el cuadro 12 con izquierda, arriba o derecha activa 104–106. `BtlAct_CheckFusionInput` valida la pareja y pide 0xF1/0xF2. Ambas rutas requieren 30 cuadros sin L3 + R3. También participa en 107 y levanta el evento 0x50 en `src/battle/btl_char_mgr.c`. | Transformar / fusionar. El uso particular del evento queda a cargo del guion de cada pelea. |
| SELECT | Bit 23. `ChrCam_UpdateInput` cicla la distancia de cámara en `src/battle/btl_char_cam_modes.c`. | Distancia de cámara. |
| Palanca derecha ↑ / ↓ | Bits 25/26. `src/battle/btl_char_action.c` usa cada pulsación para elegir el candidato anterior/siguiente con tres compañeros vivos o más contando al activo, según el modo. El cambio lo hace 107. El código de consumo no exige el doble toque que menciona `docs/systems/combat.md`. | Compañero anterior / siguiente. |
| Palanca derecha ← / → | Bits 8/10 y 18/19. `ChrCam_UpdateLockOnYaw` cambia el lado de la cámara y `ChrCam_UpdateFreeYaw` la gira bajo la condición 97/98. `src/battle/btl_char_action.c` también registra las cuatro direcciones en un campo auxiliar cuyo efecto adicional no se confirmó. | Cámara a la izquierda / derecha. |
| START, cruceta y palanca izquierda | START lo lee la pausa en `src/battle/hud_e_d.c`. `BtlInput_MergeStick` toma la cruceta por delante de la palanca izquierda para movimiento y direcciones de los combos. | Quedan fijos. |

`docs/systems/input.md` describe el recorrido desde el mando. Las máscaras se verifican en `include/battle/btl_input.h` y `BtlInput_BuildMaskTable` de `src/battle/btl_input.c`. `docs/systems/combat.md` documenta los manejadores. `BtlDecide_Main` y `BtlDecide_Attack` están en `src/battle/btl_act_h_b.c`. Las comprobaciones de transformación, fusión, relevo, poderes y habilidades están en `src/battle/btl_act_j.c`.

## Las 114 condiciones

El catálogo exacto está en `include/battle/btl_char_ctl.h` y se verifica contra el `switch` en `src/battle/btl_input.c`. Se agrupan por entradas. Una condición puede combinar varias, reutilizarse en distintos movimientos o estar habilitada solo para un personaje.

| Condiciones | Entradas y consumidores |
|---|---|
| 1–7 | Dirección, reposo, giros, ✕ y R3. Decisión de movimiento y fin de impulso en `btl_act_d.c` y `BtlDecide_Main`. |
| 8–18 | R1/R2, con exclusión del contrario y doble pulsación. Salto y movimiento vertical en `btl_act_d.c` y `BtlDecide_Main`. |
| 19–28 | L2, ✕ y variantes de dirección. Carga e impulso en `BtlDecide_Main` y `btl_act_e.c`. |
| 29–37 | ○ con o sin dirección, sostenido o recién pulsado. Guardia y esquive en `BtlDecide_Main` y `btl_act_c.c`. |
| 38–51 | 38 arriba + □; 39/43–44/49–50 guardia; 40–41 dirección vertical; 42 ✕; 45 abajo + R1 + R2 (lectura comprobada, jugada sin identificar); 46 doble L1; 47–48 dirección vertical + cualquier botón frontal; 51 nueva dirección. Transiciones, defensa y choques en `btl_char_move.c`, `btl_act_a.c`, `btl_act_c.c`, `btl_act_d.c`, `btl_act_e.c`, `btl_act_f.c` y las tablas de decisión. |
| 52–65 | □ soltado, sostenido, dirigido o combinado con △. Golpes y sus transiciones en las tablas de ataque y los manejadores de `btl_act_a.c` y `btl_act_d.c`. |
| 66–80 | △ y □ con variantes de dirección; 67 comprueba que △ se soltó o no está sostenido. Ráfagas, golpes y remates en las tablas de ataque y `btl_act_a.c`. |
| 81–96 | ○, □ y △ con dirección, guardia + △, △ sostenido/tocado y dos formas de ✕. Variantes de ataque e impulso en las tablas de decisión y `btl_act_e.c`. |
| 97–107 | Palanca derecha horizontal, toque y retención de R3, y L3 + R3. Cámara, transformación, fusión y relevo en los consumidores de arriba. |
| 108–114 | 108–110 L2 + △, 113–114 L2 + ○. 111 pide un ataque de seguimiento cuando la técnica lo indica: dirección del aviso + □, o el estado especial que comprueba △. 112 no tiene una combinación de mando que genere su bit; sigue disponible por la bandera 0x11F. Algunas condiciones también aceptan banderas del guion. Se consumen en `btl_act_j.c` y `btl_act_f.c`. |

Además de esas condiciones, los bits 27–30 de los botones frontales alimentan el botón que pide el choque de `btl_act_e.c` (máscara 0x78000000). El bit de cualquier botón frontal se usa para acortar el aturdimiento y avanzar otras secuencias en `btl_char_action.c`, `btl_act_a.c` y `btl_act_j.c`.

## Cómo se combinan los ajustes

La pantalla de PS3 asigna una entrada física a cada botón del esquema normal. Al elegir una entrada ocupada se intercambian sus dos funciones. La partida usa el mando ya convertido y ese mismo mando es el que recibe la red. «Cuadrado en los choques» sigue a la entrada asignada a Golpe.

Jugador 1 y Jugador 2 corresponden al primer y segundo mando local. La red toma el primer mando local de cada consola. Si dos botones asignados a la palanca derecha piden direcciones distintas al mismo tiempo, el mando solo puede emitir una. Se da prioridad a la palanca física y, entre botones, al orden de las direcciones de la pantalla.

Los cambios se guardan en `bt3_settings.txt` al cerrar el panel. Si falta una parte de la asignación, hay un valor fuera de rango o se repite un botón, se carga el esquema normal para ese jugador.

Después de la conversión, `BtlInput_GetKeyMask` aplica `gSaveData->key` tal como lo dejó el menú del juego. Con el esquema del juego por defecto, las acciones de la pantalla de PS3 coinciden con la tabla. Con un esquema del juego personalizado, primero se emite el botón normal indicado en la tabla y luego el juego aplica su propio ajuste de botones. Los avisos de choque que leen los bits 27–30 usan directamente el botón emitido por PS3.

## Atajo del panel

En Controles → Atajo del panel, pulsa ✕, mantén juntos al menos dos botones y suéltalos. Al menos uno debe estar fuera de la cruceta. Pulsa ○ solo para cancelar. El atajo abre y cierra el panel desde cualquiera de los dos mandos y se lee antes de los intercambios de pelea, con los botones físicos.

De fábrica el panel abre al pulsar L3 + R3. Si cambias el atajo, puedes abrirlo igual manteniendo ambas palancas pulsadas durante tres segundos. Con otro atajo, el juego recibe L3 + R3 como siempre: en las peleas por equipos es el cambio de compañero. Con el de fábrica abren el panel, así que para ese cambio hay que elegir otro atajo u otros botones de pelea.

El archivo `bt3_settings.txt` guarda el atajo como máscara decimal en `panel_buttons`, con los bits de `include/sys/pad.h`. Un valor inválido usa el atajo de fábrica (6). En Botones de pelea, «Restablecer controles» devuelve los botones del jugador elegido y el atajo del panel a sus valores de fábrica.
