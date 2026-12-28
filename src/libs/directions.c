#include <directions.h>

const int DX[DIRECTION_COUNT] = {0,     1,     1,     1,    0,     -1,     -1,  -1};
const int DY[DIRECTION_COUNT] = {-1,    -1,    0,     1,    1,      1,      0,  -1};

bool isFreeCell(const GameState *state, int x, int y){
    if((x < 0) || (x >= state->width) || (y < 0) || (y >= state->height)){
        return false;
    }

    return (BOARD_AT(state->board, state->width, y, x) > 0);
}
