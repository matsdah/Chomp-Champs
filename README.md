# ChompChamps

Juego de tablero multijugador donde **cada jugador es un proceso independiente**. Se mueven solos, compiten por las celdas de mayor puntaje y se coordinan mediante memoria compartida, semáforos y pipes POSIX. Escrito en C.

![Partida de tres jugadores en un tablero de 14 × 10](docs/partida.png)

Trabajo Práctico 1 de Sistemas Operativos, [ITBA](https://www.itba.edu.ar/).

## Cómo funciona

| Proceso | Responsabilidad |
|---|---|
| `master` | Crea el tablero y los demás procesos, valida los movimientos y atiende a los jugadores por turnos (round-robin). |
| `vista` | Dibuja el tablero y los puntajes en la terminal. |
| `jugador` | Lee el estado y elige a dónde moverse. Hay un ejecutable por cada IA y otro para jugar con el teclado. |
| `menu` | Opcional: permite elegir las IAs y las opciones de la partida, y ejecuta `master` con ellas. |

## IAs

| IA | Ejecutable | Cómo juega |
|---|---|---|
| Random | `jugador_random` | Elige cualquier movimiento válido. |
| Greedy | `jugador` | Elige siempre la celda vecina de mayor valor. |
| Lookahead | `jugador_lookahead` | Prueba todos los caminos de hasta 6 pasos y sigue el que más suma. |
| A* | `jugador_astar` | Elige la zona más valiosa que puede alcanzar y va hacia ella con A*, prefiriendo las celdas de más valor. |
| Territorial | `jugador_territorial` | Elige el movimiento que le deja más celdas a las que llega antes que los rivales. |

Porcentaje de partidas que gana la IA de cada fila, mano a mano, en 500 partidas por cruce sobre un tablero de 14 × 10 (un empate cuenta la mitad):

| | Random | Greedy | Lookahead | A* | Territorial |
|---|---|---|---|---|---|
| **Random** | - | 22% | 4% | 4% | 0% |
| **Greedy** | 78% | - | 13% | 21% | 1% |
| **Lookahead** | 96% | 87% | - | 69% | 8% |
| **A\*** | 96% | 79% | 31% | - | 9% |
| **Territorial** | 100% | 99% | 92% | 91% | - |

`make compare` repite la comparación, y también las enfrenta a todas juntas en dos tamaños de tablero.

## Compilación

El proyecto se compila utilizando Docker con la imagen de la cátedra `agodio/itba-so-multiarch:3.1`:

```bash
# Iniciar el contenedor Docker
docker run -v "${PWD}:/root" --privileged -ti agodio/itba-so-multiarch:3.1

# Dentro del contenedor, compilar:
cd /root
make clean
make
```

Los binarios generados se encuentran en la carpeta `bin/`:
- `bin/master` - Proceso principal del juego.
- `bin/vista` - Proceso de visualización.
- `bin/jugador` y `bin/jugador_<ia>` - Procesos jugadores, uno por IA.
- `bin/jugador_humano` - Jugador que se maneja con el teclado.
- `bin/menu` - Menú para configurar partidas.

## Ejecución

### Con el menú

```bash
./bin/menu
```

![Menú con tres jugadores](docs/menu.png)

Con ↑↓ se elige una fila y con ←→ se cambia su valor. Al terminar la partida se puede jugar la revancha en el mismo tablero con `R`, o volver al menú, que conserva las opciones. `Ctrl+C` durante la partida la corta sin cerrar el menú.

### Jugar contra las IAs

En el menú, elegir `Humano` para uno o más jugadores (varios se turnan en el mismo teclado). En cada turno se marcan las celdas a las que se puede ir:

![Turno de un jugador humano](docs/turno.png)

| | | |
|---|---|---|
| `Q` ↖ | `W` ↑ | `E` ↗ |
| `A` ← | | `D` → |
| `Z` ↙ | `X` ↓ | `C` ↘ |

También sirven las flechas. Las teclas presionadas fuera del turno se ignoran. La partida termina si pasan 5 minutos sin jugar; sin el menú, el límite es el de `-t`.

### Final de la partida

La vista muestra el tablero final, cómo cambió el puntaje de cada jugador y los resultados. Una línea que sigue plana hasta el final indica que el jugador quedó bloqueado:

![Gráfico de puntajes de una partida de tres jugadores](docs/grafico.png)

### Sin el menú

```bash
./bin/master [opciones]
```

### Opciones

| Flag | Descripción                           | Valor por defecto |
|------|---------------------------------------|-------------------|
| `-w` | Ancho del tablero                     | 10                |
| `-h` | Alto del tablero                      | 10                |
| `-d` | Pausa después de cada jugada (ms)     | 200               |
| `-t` | Timeout de inactividad (segundos)     | 10                |
| `-s` | Semilla para generación aleatoria     | `time(NULL)`      |
| `-v` | Path al ejecutable de la vista        | (ninguno)         |
| `-p` | Paths a los ejecutables de jugadores  | (ninguno)         |

### Ejemplos

```bash
# Juego con 2 jugadores y tablero de 15x10, con vista.
./bin/master -w 15 -h 10 -v ./bin/vista -p ./bin/jugador ./bin/jugador

# Juego con 4 jugadores, tablero de 20x15 y timeout de 30 segundos, con vista.
./bin/master -w 20 -h 15 -t 30 -v ./bin/vista -p ./bin/jugador ./bin/jugador ./bin/jugador ./bin/jugador

# Greedy contra A* y Territorial, con vista.
./bin/master -v ./bin/vista -p ./bin/jugador ./bin/jugador_astar ./bin/jugador_territorial

# Un humano contra Territorial, con 5 minutos para pensar cada jugada.
./bin/master -t 300 -v ./bin/vista -p ./bin/jugador_humano ./bin/jugador_territorial

# Juego sin vista con tablero de 10x10 (solo resultados finales).
./bin/master -w 10 -h 10 -p ./bin/jugador ./bin/jugador
```

## Tests

```bash
make test                               # Todos los casos.
bash tests/run.sh view_hung player_dead # Solo algunos.
```

Cubren partidas normales, cada IA, el jugador humano, el menú, vistas y jugadores colgados o caídos, errores de `fork`, `Ctrl+C` y la recompilación al cambiar headers. Se compila una copia en un directorio temporal, así que no modifican `bin/` ni `obj/`. Dentro de Docker requieren `--privileged`, como en el comando de arriba.

## Estructura del Proyecto

```
SO_TP1/
├── src/
│   ├── master.c              # Proceso principal
│   ├── vista.c               # Proceso de visualización
│   ├── jugador.c             # Proceso de jugador
│   ├── humano.c              # Jugador manejado con el teclado
│   ├── menu.c                # Menú
│   ├── ai/                   # Una IA por archivo: cada una implementa chooseMove
│   │   ├── random.c
│   │   ├── greedy.c
│   │   ├── lookahead.c
│   │   ├── astar.c
│   │   └── territorial.c
│   └── libs/
│       ├── gameLogic.c       # Lógica del juego
│       ├── viewRender.c      # Renderizado de tablero
│       ├── scoreChart.c      # Gráfico de puntajes del final
│       ├── playerAI.c        # Lo que comparten todos los jugadores
│       ├── aiCatalog.c       # Nombre y ejecutable de cada tipo de jugador
│       ├── directions.c      # Direcciones de movimiento
│       ├── searchWindow.c    # Distancias dentro de una zona del tablero
│       ├── menuState.c       # Opciones del menú
│       ├── menuScreen.c      # Dibujo del menú
│       ├── keyboard.c        # Lectura del teclado
│       ├── shmState.c        # Memoria compartida (estado)
│       ├── shmSync.c         # Memoria compartida (semaforos)
│       ├── shmCommon.c       # Funciones comunes de shm
│       └── paramsHandler.c   # Parseo de argumentos
├── inc/                      # Un header por cada archivo de libs/, y además:
│   ├── structures.h          # Estructuras de datos
│   └── theme.h               # Colores y símbolos de la terminal
├── tests/
│   ├── run.sh                # Compila y corre los casos en paralelo
│   ├── cases.sh              # Casos de prueba
│   ├── ai_board.c            # Hace jugar a una IA en un tablero dibujado
│   ├── compare.sh            # Compara las IAs (make compare)
│   ├── compare.c
│   └── shim.c                # Provoca fallas de fork (LD_PRELOAD)
├── Makefile
└── README.md
```


## Decisiones de diseño

- Se separó el sistema en tres procesos: `master`, `vista` y `jugador`. El menú es un programa aparte que `master` no conoce: le pasa los mismos argumentos que se escribirían a mano.
- Cada jugador copia el estado y libera el lock antes de pensar, para que una IA lenta no frene al resto.
- Se usa memoria compartida POSIX para estado y sincronización:
  - `/game_state` contiene tablero, jugadores y estado global.
  - `/game_sync` contiene semáforos.
- `master` escribe con exclusividad y `vista/jugadores` leen con lock de lectura.
- Atención round-robin (circular) para evitar sesgos sistemáticos.

## Limitaciones y consideraciones

- Puede haber como máximo 9 jugadores simultáneos.
- El tablero debe tener dimensiones mínimas de 10x10.
- No ejecutar el programa con un delay (-d) mayor a timeout (-t).

## Problemas encontrados y como se solucionaron

- **Errores de includes POSIX en LSP/Windows**: en algunos entornos aparecían errores por `semaphore.h`/`unistd.h`. Se validó siempre con compilación real Linux/WSL y contenedor de cátedra.
- **Salida intercalada entre `master` y `vista`**: se ajustó la secuencia final de render y espera para evitar mezclas de impresion.
- **Bloqueo al cortar con `Ctrl+C`**: se ajustó el cleanup para no quedar esperando indefinidamente confirmaciones de render cuando hay interrupción por señal.
- **Cortes tempranos por timeout**: se revisó el orden del chequeo de fin de juego en el loop principal para evaluar timeout después de intentar procesar el turno actual.

## Limpieza

```bash
rm -f /dev/shm/game_state /dev/shm/game_sync /dev/shm/sem.*
make clean
```

Esto elimina las carpetas `obj/` y `bin/`, junto con todos los archivos generados previamente.

## Citas de fragmentos de código / uso de IA

- Se utilizaron modelos de IA como asistencia para tareas de refactoreo, revisión de consistencia y detección de funciones/macros/includes no utilizados.
- Toda implementación de IA fue revisada y adaptada manualmente.

## Autores

Mateo Andrioli y Santino Giambelluca.

## Licencia

[MIT](LICENSE.md)
