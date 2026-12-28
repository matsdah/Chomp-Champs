#include <playerAI.h>
#include <directions.h>

/*
** lookahead.c -> prueba todos los caminos de hasta SEARCH_DEPTH pasos y da el primero del que más suma.
** No tiene en cuenta a los rivales. Evita los callejones porque un camino corto suma menos.
*/

#ifndef SEARCH_DEPTH
#define SEARCH_DEPTH 6
#endif

/* Celdas del camino en curso, que no se pueden volver a usar. */
static int pathX[SEARCH_DEPTH];
static int pathY[SEARCH_DEPTH];

static bool isInPath(int x, int y, int length){
    for(int i = 0; i < length; i++){
        if((pathX[i] == x) && (pathY[i] == y)){
            return true;
        }
    }

    return false;
}

/* Mayor suma alcanzable desde (x, y) con los pasos restantes. En firstDir deja el primer paso. */
static int bestPathValue(const GameState *state, int x, int y, int depth, int *firstDir){
    int best = 0;

    for(int dir = 0; dir < DIRECTION_COUNT; dir++){
        int nx = x + DX[dir];
        int ny = y + DY[dir];

        if(!isFreeCell(state, nx, ny) || isInPath(nx, ny, depth)){
            continue;
        }

        int total = BOARD_AT(state->board, state->width, ny, nx);

        if(depth + 1 < SEARCH_DEPTH){
            pathX[depth] = nx;
            pathY[depth] = ny;
            total += bestPathValue(state, nx, ny, depth + 1, NULL);
        }

        if(total > best){
            best = total;

            if(firstDir != NULL){
                *firstDir = dir;
            }
        }
    }

    return best;
}

unsigned char chooseMove(const GameState *state, int myIndex){
    const Player *me = &state->players[myIndex];
    int bestDir = 0;

    bestPathValue(state, me->x, me->y, 0, &bestDir);

    return (unsigned char)bestDir;
}
