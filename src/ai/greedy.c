#include <playerAI.h>
#include <directions.h>

/*
** greedy.c -> elige la celda vecina de mayor valor.
*/

unsigned char chooseMove(const GameState *state, int myIndex){
    const Player *me = &state->players[myIndex];
    int bestDir = 0;        /* Si no hay movimientos válidos, devuelve 0 (Norte). */
    int bestValue = 0;

    for(int dir = 0; dir < DIRECTION_COUNT; dir++){
        int x = me->x + DX[dir];
        int y = me->y + DY[dir];

        if(!isFreeCell(state, x, y)){
            continue;
        }

        int value = BOARD_AT(state->board, state->width, y, x);

        if(value > bestValue){
            bestValue = value;
            bestDir = dir;
        }
    }

    return (unsigned char)bestDir;
}
