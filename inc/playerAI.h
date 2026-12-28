#ifndef PLAYER_AI_H
#define PLAYER_AI_H

#include <structures.h>

/*
** Elige la dirección a la que se mueve el jugador myIndex. La implementa cada IA de src/ai/, y cada
** ejecutable de jugador se enlaza con una sola. Se llama únicamente si hay algún movimiento válido.
*/
unsigned char chooseMove(const GameState *state, int myIndex);

/* Busca el indice del jugador actual comparando PIDs. */
int findMyIndex(const GameState *state);

/* Chequea la validez de los argumentos width y height. */
int checkArguments(char * argv[], size_t * width, size_t *height);

/* Ejecuta el bucle principal del jugador. */
void runLoop(const GameState *state, SyncData *sync, int myIndex, size_t width, size_t height);

#endif
