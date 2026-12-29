#include <playerAI.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <errno.h>
#include <stdio.h>
#include <shmState.h>
#include <shmSync.h>

/*
** playerAI.c -> lo que comparten todos los jugadores: encontrarse en el estado, esperar el turno y
** enviar la jugada. Cada IA de src/ai/, o humano.c, aporta su chooseMove.
*/

/* Memoria compartida de la partida en curso, para isGameOver. */
static const GameState *liveState = NULL;
static SyncData *liveSync = NULL;

bool isGameOver(){
    if(acquireReadLock(liveSync) == -1){
        return true;
    }

    bool gameOver = liveState->gameOver;

    return (releaseReadLock(liveSync) == -1) || gameOver;
}

int findMyIndex(const GameState *state){
    pid_t myPid = getpid();     

    /* Buscar el índice del jugador actual en el estado del juego */
    for(int i = 0; i < state->playerCount; i++){
        if(state->players[i].pid == myPid){
            return i;
        }
    }

    return -1;      /* No encontre el indice actual del jugador.*/
}

int checkArguments(char * argv[], size_t * width, size_t *height){
    char *endptr;

    /* Chequeo el ancho del tablero. */
    errno = 0;
    long w = strtol(argv[1], &endptr, 10);

    if((errno == ERANGE) || (*endptr != '\0') || (w <= 0) || (w > USHRT_MAX)){
        fprintf(stderr, "Error: Ancho invalido '%s'. Debe de ser un valor positivo, menor o igual a %u.\n", argv[1], USHRT_MAX);
        return -1;
    }

    /* Chequeo el alto del tablero. */
    errno = 0;
    long h = strtol(argv[2], &endptr, 10);

    if((errno == ERANGE) || (*endptr != '\0') || (h <= 0) || (h > USHRT_MAX)){
        fprintf(stderr, "Error: Alto invalido '%s'. Debe de ser un valor positivo, menor o igual a %u.\n", argv[2], USHRT_MAX);
        return -1;
    }

    *width = (size_t)w;
    *height = (size_t)h;
    return 0;   /* Argumentos válidos. */
}

void runLoop(const GameState *state, SyncData *sync, int myIndex, size_t width, size_t height){
    /* La jugada se calcula sobre una copia y sin el lock, para que una IA lenta no frene al resto. */
    size_t stateSize = stateGetSize(width, height);
    GameState *snapshot = malloc(stateSize);

    if(snapshot == NULL){
        perror("Error reservando memoria para la copia del estado");
        return;
    }

    liveState = state;
    liveSync = sync;

    int shouldExit = 0;

    while(!shouldExit){
        /* Esperar la autorización del master para jugar el turno. */
        int semResult;

        do{
            semResult = sem_wait(&sync->playerSem[myIndex]);
        }while((semResult == -1) && (errno == EINTR));

        if(semResult == -1){
            break;
        }

        if(acquireReadLock(sync) == -1){
            break;
        }

        memcpy(snapshot, state, stateSize);

        if(releaseReadLock(sync) == -1){
            break;
        }

        if(snapshot->gameOver){
            shouldExit = 1;
        }else{
            unsigned char move = chooseMove(snapshot, myIndex);

            if(move == NO_MOVE){
                break;
            }

            ssize_t bytesWritten;

            do{
                bytesWritten = write(STDOUT_FILENO, &move, 1);
            }while((bytesWritten == -1) && (errno == EINTR));

            if(bytesWritten != 1){
                shouldExit = 1;
            }
        }
    }

    free(snapshot);
}
