# MK1 PC: notas técnicas

ROM: *Mortal Kombat*, T-Unit rev 5.0 (`mk` en MAME). Las direcciones de RAM son índices de palabra de 16 bits.

## Estado del juego (RAM)
| Palabra | Qué es |
|---|---|
| `0x5120` / `0x514e` | estado de P1 / P2: 0 no juega (demo), 1 jugando, 2 continue, 3 eligiendo, 4 recién elegido |
| `0x5187` | 1 mientras hay un combate en pantalla (también en las demos) |
| `0x5182` | escenario: 0 Courtyard, 1 Palace Gates, 2 Warrior Shrine, 3 The Pit, 5 Goro's Lair, 7 Throne Room, 9 The Pit Bottom |
| `0x5129` / `0x5157` | luchador: 0 Cage, 1 Kano, 2 Raiden, 3 Liu Kang, 4 Scorpion, 5 Sub-Zero, 6 Sonya |
| `0x5130` / `0x515e` | vida (161 = llena) |
| `0x518d` / `0x518e` | dígitos del reloj en pantalla (solo una copia) |

El modo (`FrontMenu::rmode`) sale de las tres primeras. La palabra `0x0a86`, usada en versiones anteriores, no vale: cambia con el escenario.

## Botones
IN0: b0-3 palanca, b4 High Punch, b5 Block, b6 High Kick. IN2: b0 Low Punch, b1 Low Kick. P2 = IN0 << 8, IN2 << 4.

## Color Edit
- La ROM tiene tres paletas por luchador (`TUnit::rom_pal`): normal, la de P2 cuando ambos son el mismo, y la de congelado / electrocutado (la normal con luz azul).
- Cada cuadro se comparan todos los bloques de paleta con esas tres; se colorea solo el que contiene una de ellas, entrada por entrada, y se deshace exactamente lo escrito.
- Un bloque coloreado que pasa a una versión uniformemente más oscura (fundido, fatality de Raiden) conserva los colores, con la misma luz. La luz solo puede bajar: si
  sube, el juego ha puesto otra cosa en el bloque.
- START sobre el luchador = colores propios; un botón normal = originales.

## VERSUS
Con los dos luchadores elegidos se abre SELECT STAGE; el escenario se escribe en `0x5182` hasta que empieza el combate. Al acabar, la placa se reinicia y se vuelve a la
selección. The Pit Bottom no tiene nombre en la pantalla BATTLE del arcade: se añade en memoria.

## Reloj
La cuenta real va en los registros A11 (decenas) y A10 (unidades) de un proceso cuyo sitio en la RAM cambia en cada pelea. Por eso `TUnit::set_clock` cambia en memoria las
instrucciones de su bucle (`0x93ed6` valor inicial, `0x93f12` resta): límite 99, 60, 30 o reloj parado. PRACTICE siempre va sin límite (signo infinito); ARCADE y
VERSUS usan OPTION > TIME LIMIT.

## Sonido
Placa ADPCM de Williams: 6809 (`src/m6809.cpp`), YM2151 (ymfm), OKI6295 y DAC (`src/wadpcm.cpp`), según TriUnit Recomp (BSD-3). La placa tarda alrededor de un segundo en
arrancar; ese arranque se hace dentro de `reset()` para que el primer sonido salga al momento, y acaba con un comando de silencio: sin recibir ninguno, la placa toca
su señal de encendido 1,5 s después. Menús: mover `0xa3`, aceptar `0xa5`, volver / salir `0xa6`.

## START y FREE PLAY
START en la demo lleva a la pantalla de título (con su música); el segundo START abre el menú. El texto "FREE PLAY" (`0xc30c2` del programa) se cambia en memoria:
"PRESS START" en la selección, vacío en la demo y en el continue.

## Imagen
Recorte fijo de 2 px a la izquierda, 5 arriba, 11 a la derecha y 4 abajo (`CROP_*` en `pc/main.cpp`). Fuentes de los menús: la de 16 px de "CHOOSE YOUR FIGHTER" y la de
8 px de las historias, leídas de la ROM de gráficos (`src/romfont.cpp`).

## Dificultad
OPTION > DIFFICULTY cambia el "Computer Difficulty" de la CMOS (palabra 2107, suma en 2217); se aplica desde la siguiente partida.
