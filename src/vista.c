#include <viewRender.h>
#include <scoreChart.h>
#include <shmState.h>
#include <shmSync.h>
#include <stdio.h>
#include <stdlib.h>
#include <semaphore.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <string.h>

/* 
** vista.c -> Renderizar el estado del juego en la terminal, espera notificaciones del master 
** para actualizar la vista, copia el estado con lock de lectura y dibuja desde la copia el tablero 
** y las estadisticas de cada jugador. Al final muestra el tablero final y las estadisticas finales.
*/

/* Tamaño del buffer de salida: cada cuadro se escribe de una vez y no línea por línea. */
#define OUTPUT_BUFFER_SIZE (64 * 1024)

/* global flag used to detect interruptions from a signal. */
static volatile sig_atomic_t gInterrupted = 0;

static void signalHandler(int sig){
    (void)sig;
    gInterrupted = 1;
}

static int parseDimension(const char *value, size_t *out, const char *name){
    char *endptr = NULL;
    errno = 0;
    unsigned long parsed = strtoul(value, &endptr, 10);

    if(errno != 0 || endptr == value || *endptr != '\0' || parsed == 0 || parsed > USHRT_MAX){
        fprintf(stderr, "Error: %s invalido '%s'. Debe estar entre 1 y %u.\n", name, value, USHRT_MAX);
        return -1;
    }

    *out = (size_t)parsed;
    return 0;
}

int main(int argc, char *argv[]){
    if(argc != 3){
        fprintf(stderr, "Uso: %s <width> <height>\n", argv[0]);
        return 1;
    }

    size_t width = 0;
    size_t height = 0;

    if(parseDimension(argv[1], &width, "width") == -1 || parseDimension(argv[2], &height, "height") == -1){
        return 1;
    }

    struct sigaction sa;
    sa.sa_handler = signalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if(sigaction(SIGINT, &sa, NULL) == -1){
        perror("Error en sigaction");
        return 1;
    }

    int syncFd = -1;        /* File descriptor de sincronizacion del juego. */
    int stateFd = -1;       /* File descriptor de estado del juego. */

    SyncData *sync = NULL;      /* Puntero a la estructura de sincronizacion del juego. */
    GameState *state = NULL;    /* Puntero a la estructura de estado del juego. */

    /* Flag para que la ultima impresion de la pantalla sea en la pantalla principal. */
    bool shouldPrintFinalOnMainScreen = false;

    if(syncOpen(&syncFd, &sync) == -1){
        /* Fallo la sincronizacion, muestro mensaje de error. */
        perror("Error de sincronizacion - syncOpen");
        return 1;
    }

    if(stateOpen(&stateFd, &state, width, height) == -1){
        /* Fallo la apertura del estado del juego, muestro mensaje de error. */
        perror("Error de estado - stateOpen");
        syncClose(syncFd, sync);
        return 1;
    }

    /*
    ** Copia local del estado. Se dibuja desde ella y sin el lock: si la terminal se bloquea,
    ** la vista no frena al master ni a los jugadores.
    */
    size_t stateSize = stateGetSize(width, height);
    GameState *snapshot = malloc(stateSize);

    if(snapshot == NULL){
        perror("Error reservando memoria para la copia del estado");
        stateClose(stateFd, state, width, height);
        syncClose(syncFd, sync);
        return 1;
    }

    ScoreHistory history = {0};     /* Puntajes de la partida, para el gráfico final. */

    setvbuf(stdout, NULL, _IOFBF, OUTPUT_BUFFER_SIZE);
    enterAlternateScreen();

    /* Loop principal de RENDERIZADO. */
    while(1){
        if(gInterrupted){
            break;
        }

        int waitRes;
        do{
            /* Espera a que el master notifique que se necesita imprimir. */
            waitRes = sem_wait(&sync->printNeeded);
        }while((waitRes == -1) && (errno == EINTR) && !gInterrupted);

        if(gInterrupted){
            break;
        }

        if(waitRes == -1){
            perror("Error en sem_wait printNeeded");
            break;
        }

        if(acquireReadLock(sync) == -1){
            break;
        }

        memcpy(snapshot, state, stateSize);

        if(releaseReadLock(sync) == -1){
            break;
        }

        recordScores(&history, snapshot);

        if(snapshot->gameOver){
            /* Si termina el juego, muestro el tablero final y las estadisticas. */
            shouldPrintFinalOnMainScreen = true;

            if(sem_post(&sync->renderDone) == -1){
                perror("Error en sem_post renderDone");
                break;
            }

            break;      /* Salgo del loop principal. */
        }

        /* Por cada iteración del loop principal, actualizo la vista del juego junto con estadisticas. */
        renderFrame(snapshot);

        if(sem_post(&sync->renderDone) == -1){
            perror("Error en sem_post renderDone");
            break;
        }
    }

    leaveAlternateScreen();

    if(shouldPrintFinalOnMainScreen){
        renderFinalBoard(snapshot);
        renderScoreChart(&history, snapshot);
        renderResults(snapshot);
        fflush(stdout);
    }

    freeScoreHistory(&history);
    free(snapshot);

    /* Cierro los recursos de sincronizacion (semaforos, pipes). */
    if(syncClose(syncFd, sync) == -1){
        perror("Error en syncClose.");
    }

    /* Cierro los recursos de estado del juego. */
    if(stateClose(stateFd, state, width, height) == -1){
        perror("Error en stateClose.");
    }

    /* El master imprime los resultados si la vista no llegó a mostrarlos. */
    return (shouldPrintFinalOnMainScreen || gInterrupted) ? 0 : 1;
}