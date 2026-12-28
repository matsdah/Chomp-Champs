#include <playerAI.h>
#include <directions.h>
#include <searchWindow.h>

/*
** astar.c -> elige como objetivo la zona más valiosa que puede alcanzar y va hacia ella con A*.
** Entrar a una celda cuesta menos cuanto más vale, así que el camino también junta puntos.
** Mantiene el objetivo entre turnos hasta llegar o hasta que un rival lo capture o lo encierre.
*/

/* Una zona son las celdas a esta distancia o menos del objetivo. */
#define AREA_RADIUS 2

/* Evita que un objetivo pegado al jugador gane solo por estar cerca. */
#ifndef DISTANCE_OFFSET
#define DISTANCE_OFFSET 12
#endif

/* Costo de entrar a una celda de valor v: STEP_COST_BASE - v. La más barata cuesta 1. */
#define STEP_COST_BASE 10
#define MIN_STEP_COST 1

/* Conserva decimales al dividir por la distancia. */
#define UTILITY_SCALE 1000

static int absolute(int value){
    return (value < 0) ? -value : value;
}

/* Costo mínimo posible entre dos celdas. Nunca excede el real: así A* encuentra el mejor camino. */
static int heuristic(Cell from, Cell to){
    int dx = absolute(from.x - to.x);
    int dy = absolute(from.y - to.y);

    return MIN_STEP_COST * ((dx > dy) ? dx : dy);
}

/* Suma de las celdas alcanzables que rodean a center, incluida ella. */
static int areaValue(const GameState *state, const SearchWindow *window, const int distances[], Cell center){
    int total = 0;

    for(int y = center.y - AREA_RADIUS; y <= center.y + AREA_RADIUS; y++){
        for(int x = center.x - AREA_RADIUS; x <= center.x + AREA_RADIUS; x++){
            int index = windowIndex(window, x, y);

            if((index >= 0) && (distances[index] > 0)){
                total += BOARD_AT(state->board, state->width, y, x);
            }
        }
    }

    return total;
}

/* Busca la zona con mejor relación entre valor y distancia. Devuelve false si no hay celdas alcanzables. */
static bool chooseTarget(const GameState *state, const SearchWindow *window, Cell start, Cell *target){
    static int distances[WINDOW_CELLS];
    int bestUtility = 0;

    computeDistances(state, window, &start, 1, NULL, distances);

    for(int i = 0; i < WINDOW_CELLS; i++){
        if(distances[i] <= 0){
            continue;
        }

        Cell cell = windowCell(window, i);
        int utility = (areaValue(state, window, distances, cell) * UTILITY_SCALE) / (distances[i] + DISTANCE_OFFSET);

        if(utility > bestUtility){
            bestUtility = utility;
            *target = cell;
        }
    }

    return (bestUtility > 0);
}

/* A* de start a target. Devuelve la dirección del primer paso, o -1 si no hay camino. */
static int firstStepTowards(const GameState *state, const SearchWindow *window, Cell start, Cell target){
    static int cost[WINDOW_CELLS];          /* Costo del mejor camino conocido, o UNREACHABLE. */
    static int firstDir[WINDOW_CELLS];      /* Primer paso de ese camino. */
    static bool isClosed[WINDOW_CELLS];
    static int open[WINDOW_CELLS];
    int openCount = 0;
    int goal = windowIndex(window, target.x, target.y);
    int origin = windowIndex(window, start.x, start.y);

    if(goal < 0){
        return -1;
    }

    for(int i = 0; i < WINDOW_CELLS; i++){
        cost[i] = UNREACHABLE;
        isClosed[i] = false;
    }

    cost[origin] = 0;
    firstDir[origin] = -1;
    open[openCount++] = origin;

    while(openCount > 0){
        /* Saca la celda abierta con menor costo estimado hasta el objetivo. */
        int best = 0;
        int bestEstimate = cost[open[0]] + heuristic(windowCell(window, open[0]), target);

        for(int i = 1; i < openCount; i++){
            int estimate = cost[open[i]] + heuristic(windowCell(window, open[i]), target);

            if(estimate < bestEstimate){
                bestEstimate = estimate;
                best = i;
            }
        }

        int current = open[best];
        open[best] = open[--openCount];

        if(current == goal){
            return firstDir[current];
        }

        isClosed[current] = true;
        Cell cell = windowCell(window, current);

        for(int dir = 0; dir < DIRECTION_COUNT; dir++){
            int x = cell.x + DX[dir];
            int y = cell.y + DY[dir];
            int next = windowIndex(window, x, y);

            if((next < 0) || isClosed[next] || !isFreeCell(state, x, y)){
                continue;
            }

            int newCost = cost[current] + STEP_COST_BASE - BOARD_AT(state->board, state->width, y, x);

            if((cost[next] != UNREACHABLE) && (cost[next] <= newCost)){
                continue;
            }

            if(cost[next] == UNREACHABLE){
                open[openCount++] = next;
            }

            cost[next] = newCost;
            firstDir[next] = (current == origin) ? dir : firstDir[current];
        }
    }

    return -1;
}

unsigned char chooseMove(const GameState *state, int myIndex){
    static Cell target = {-1, -1};
    Cell start = {state->players[myIndex].x, state->players[myIndex].y};
    SearchWindow window = {start.x, start.y};
    int dir = -1;

    if(isFreeCell(state, target.x, target.y)){
        dir = firstStepTowards(state, &window, start, target);
    }

    if((dir == -1) && chooseTarget(state, &window, start, &target)){
        dir = firstStepTowards(state, &window, start, target);
    }

    return (unsigned char)((dir == -1) ? 0 : dir);
}
