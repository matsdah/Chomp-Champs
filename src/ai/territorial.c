#include <playerAI.h>
#include <directions.h>
#include <searchWindow.h>

/*
** territorial.c -> elige el movimiento que le deja más territorio: las celdas a las que llega antes
** que cualquier rival. Un movimiento que lo encierra le deja poco territorio, así que lo evita.
*/

/* Peso de los puntos inmediatos frente al territorio, que promete puntos pero no los asegura. */
#ifndef IMMEDIATE_WEIGHT
#define IMMEDIATE_WEIGHT 8
#endif

/* Valor de las celdas a las que se llega desde mine antes que los rivales. */
static int territoryValue(const GameState *state, const SearchWindow *window, Cell mine, const Cell rivals[], int rivalCount){
    static int myDistances[WINDOW_CELLS];
    static int rivalDistances[WINDOW_CELLS];
    int total = 0;

    computeDistances(state, window, &mine, 1, NULL, myDistances);
    computeDistances(state, window, rivals, rivalCount, &mine, rivalDistances);

    for(int i = 0; i < WINDOW_CELLS; i++){
        if(myDistances[i] <= 0){
            continue;
        }

        /* A igual distancia llega primero el rival, porque mueve antes que mi próximo turno. */
        if((rivalDistances[i] == UNREACHABLE) || (myDistances[i] < rivalDistances[i])){
            Cell cell = windowCell(window, i);
            total += BOARD_AT(state->board, state->width, cell.y, cell.x);
        }
    }

    return total;
}

unsigned char chooseMove(const GameState *state, int myIndex){
    const Player *me = &state->players[myIndex];
    SearchWindow window = {me->x, me->y};
    Cell rivals[CANT_PLAYERS];
    int rivalCount = 0;
    int bestDir = 0;
    int bestScore = -1;

    for(int i = 0; i < state->playerCount; i++){
        if((i != myIndex) && state->players[i].isValid){
            rivals[rivalCount].x = state->players[i].x;
            rivals[rivalCount].y = state->players[i].y;
            rivalCount++;
        }
    }

    for(int dir = 0; dir < DIRECTION_COUNT; dir++){
        Cell next = {me->x + DX[dir], me->y + DY[dir]};

        if(!isFreeCell(state, next.x, next.y)){
            continue;
        }

        int score = (IMMEDIATE_WEIGHT * BOARD_AT(state->board, state->width, next.y, next.x))
                    + territoryValue(state, &window, next, rivals, rivalCount);

        if(score > bestScore){
            bestScore = score;
            bestDir = dir;
        }
    }

    return (unsigned char)bestDir;
}
