# ChompChamps

Juego de tablero multijugador donde **cada jugador es un proceso independiente**. Se mueven solos, compiten por las celdas de mayor puntaje y se coordinan mediante memoria compartida, semáforos y pipes POSIX. Escrito en C.

![Partida de tres jugadores en un tablero de 14 × 10](docs/partida.png)

Trabajo Práctico 1 de Sistemas Operativos, [ITBA](https://www.itba.edu.ar/).

## Cómo funciona

| Proceso | Responsabilidad |
|---|---|
| `master` | Crea el tablero y los demás procesos, valida los movimientos y atiende a los jugadores por turnos (round-robin). |
| `vista` | Dibuja el tablero y los puntajes en la terminal. |
| `jugador` | Lee el estado y elige la celda vecina de mayor valor (estrategia greedy). |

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
- `bin/jugador` - Proceso jugador con IA.

## Ejecución

### Sintaxis

```bash
./bin/master [opciones]
```

### Opciones

| Flag | Descripción                           | Valor por defecto |
|------|---------------------------------------|-------------------|
| `-w` | Ancho del tablero                     | 10                |
| `-h` | Alto del tablero                      | 10                |
| `-d` | Delay entre turnos (ms)               | 200               |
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

# Juego sin vista con tablero de 10x10 (solo resultados finales).
./bin/master -w 10 -h 10 -p ./bin/jugador ./bin/jugador
```

## Tests

```bash
make test                               # Todos los casos.
bash tests/run.sh view_hung player_dead # Solo algunos.
```

Cubren partidas normales, vistas y jugadores colgados o caídos, errores de `fork`, `Ctrl+C` y la recompilación al cambiar headers. Se compila una copia en un directorio temporal, así que no modifican `bin/` ni `obj/`. Dentro de Docker requieren `--privileged`, como en el comando de arriba.

## Estructura del Proyecto

```
SO_TP1/
├── src/
│   ├── master.c              # Proceso principal
│   ├── vista.c               # Proceso de visualización
│   ├── jugador.c             # Proceso de jugador
│   └── libs/
│       ├── gameLogic.c       # Lógica del juego
│       ├── viewRender.c      # Renderizado de tablero
│       ├── playerAI.c        # Inteligencia artificial
│       ├── shmState.c        # Memoria compartida (estado)
│       ├── shmSync.c         # Memoria compartida (semaforos)
│       ├── shmCommon.c       # Funciones comunes de shm
│       └── paramsHandler.c   # Parseo de argumentos
├── inc/
│   ├── structures.h          # Estructuras de datos
│   ├── gameLogic.h
│   ├── viewRender.h
│   ├── playerAI.h
│   ├── shmState.h
│   ├── shmSync.h
│   ├── shmCommon.h
│   └── paramsHandler.h
├── tests/
│   ├── run.sh                # Compila y corre los casos en paralelo
│   ├── cases.sh              # Casos de prueba
│   └── shim.c                # Provoca fallas de fork (LD_PRELOAD)
├── Makefile
└── README.md
```


## Decisiones de diseño

- Se separó el sistema en tres procesos: `master`, `vista` y `jugador`.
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
