/*
** ai_board.c -> hace jugar a una IA sola sobre un tablero dibujado a mano, para probar qué decide.
** Uso: ai_board <pasos> <fila> [fila ...]
**   A es la IA, B un rival que no se mueve, # una celda capturada y los dígitos son celdas libres.
** Imprime los puntos que junta, o "invalido" si elige una celda que no puede usar.
*/
#include <gameLogic.h>
#include <playerAI.h>
#include <shmState.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[]){
    int steps = atoi(argv[1]);
    char **rows = &argv[2];
    size_t height = (size_t)argc - 2;
    size_t width = strlen(rows[0]);
    GameState *state = calloc(1, stateGetSize(width, height));
    PlayerProcess processes[CANT_PLAYERS] = {0};

    state->width = (unsigned short)width;
    state->height = (unsigned short)height;
    state->playerCount = 1;

    for(size_t y = 0; y < height; y++){
        for(size_t x = 0; x < width; x++){
            char symbol = rows[y][x];
            int player = (symbol == 'B') ? 1 : 0;

            if((symbol == 'A') || (symbol == 'B')){
                state->players[player].x = (unsigned short)x;
                state->players[player].y = (unsigned short)y;
                state->players[player].isValid = true;
                state->playerCount = (unsigned char)((player + 1 > state->playerCount) ? player + 1 : state->playerCount);
            }

            BOARD_AT(state->board, width, y, x) = (symbol >= '1' && symbol <= '9') ? (signed char)(symbol - '0') : (signed char)-player;
        }
    }

    checkGameOver(state, processes, 0, 0);

    for(int i = 0; (i < steps) && state->players[0].isValid; i++){
        unsigned char dir = chooseMove(state, 0);

        if(!validateMove(state, 0, dir)){
            printf("invalido\n");
            return 1;
        }

        applyMove(state, 0, dir);
        checkGameOver(state, processes, 0, 0);
    }

    printf("%u\n", state->players[0].score);
    free(state);
    return 0;
}
