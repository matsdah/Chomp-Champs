#ifndef SEARCH_WINDOW_H
#define SEARCH_WINDOW_H

#include <structures.h>

/*
** Las búsquedas se limitan a una ventana cuadrada centrada en el jugador: el tablero puede tener
** hasta 65535 celdas de lado y recorrerlo entero en cada turno sería demasiado lento.
*/
#define WINDOW_RADIUS 20
#define WINDOW_SIDE (2 * WINDOW_RADIUS + 1)
#define WINDOW_CELLS (WINDOW_SIDE * WINDOW_SIDE)

/* Distancia de una celda a la que no se puede llegar. */
#define UNREACHABLE (-1)

/* Ventana de búsqueda, dada por la posición de su centro en el tablero. */
typedef struct {
    int centerX;
    int centerY;
} SearchWindow;

/* Posición en el tablero. */
typedef struct {
    int x;
    int y;
} Cell;

/* Índice de (x, y) dentro de la ventana, o -1 si queda afuera. */
int windowIndex(const SearchWindow *window, int x, int y);

/* Posición en el tablero del índice de una ventana. */
Cell windowCell(const SearchWindow *window, int index);

/*
** Pasos necesarios para llegar a cada celda libre de la ventana desde la más cercana de sources.
** blocked es una celda que se considera ocupada, o NULL. Las celdas sin camino quedan en UNREACHABLE.
*/
void computeDistances(const GameState *state, const SearchWindow *window, const Cell sources[], int sourceCount, const Cell *blocked, int distances[WINDOW_CELLS]);

#endif
