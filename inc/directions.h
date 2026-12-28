#ifndef DIRECTIONS_H
#define DIRECTIONS_H

#include <structures.h>

/* Desplazamientos por dirección: 0 = Norte y sigue en sentido horario hasta 7 = Noroeste. */
extern const int DX[DIRECTION_COUNT];
extern const int DY[DIRECTION_COUNT];

/* Indica si (x, y) está dentro del tablero y nadie la capturó. */
bool isFreeCell(const GameState *state, int x, int y);

#endif
