#include <playerAI.h>
#include <directions.h>
#include <stdlib.h>

/*
** random.c -> elige al azar entre los movimientos válidos.
*/

/* Semilla tomada del tablero inicial: con el mismo -s la partida se repite igual. */
static unsigned int seedFromBoard(const GameState *state, int myIndex){
    size_t cells = (size_t)state->width * state->height;
    unsigned int hash = 2166136261u + (unsigned int)myIndex;

    for(size_t i = 0; i < cells; i++){
        hash = (hash ^ (unsigned char)state->board[i]) * 16777619u;
    }

    return hash;
}

unsigned char chooseMove(const GameState *state, int myIndex){
    static bool isSeeded = false;
    const Player *me = &state->players[myIndex];
    int options[DIRECTION_COUNT];
    int count = 0;

    if(!isSeeded){
        srand(seedFromBoard(state, myIndex));
        isSeeded = true;
    }

    for(int dir = 0; dir < DIRECTION_COUNT; dir++){
        if(isFreeCell(state, me->x + DX[dir], me->y + DY[dir])){
            options[count++] = dir;
        }
    }

    return (unsigned char)((count > 0) ? options[rand() % count] : 0);
}
