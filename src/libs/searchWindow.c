#include <searchWindow.h>
#include <directions.h>

int windowIndex(const SearchWindow *window, int x, int y){
    int col = x - window->centerX + WINDOW_RADIUS;
    int row = y - window->centerY + WINDOW_RADIUS;

    if((col < 0) || (col >= WINDOW_SIDE) || (row < 0) || (row >= WINDOW_SIDE)){
        return -1;
    }

    return (row * WINDOW_SIDE) + col;
}

Cell windowCell(const SearchWindow *window, int index){
    Cell cell = {
        .x = (index % WINDOW_SIDE) + window->centerX - WINDOW_RADIUS,
        .y = (index / WINDOW_SIDE) + window->centerY - WINDOW_RADIUS
    };

    return cell;
}

void computeDistances(const GameState *state, const SearchWindow *window, const Cell sources[], int sourceCount, const Cell *blocked, int distances[WINDOW_CELLS]){
    int queue[WINDOW_CELLS];
    int head = 0;
    int tail = 0;

    for(int i = 0; i < WINDOW_CELLS; i++){
        distances[i] = UNREACHABLE;
    }

    for(int i = 0; i < sourceCount; i++){
        int index = windowIndex(window, sources[i].x, sources[i].y);

        if((index >= 0) && (distances[index] == UNREACHABLE)){
            distances[index] = 0;
            queue[tail++] = index;
        }
    }

    /* Recorrido a lo ancho: cada celda se alcanza por primera vez por el camino más corto. */
    while(head < tail){
        int current = queue[head++];
        Cell cell = windowCell(window, current);

        for(int dir = 0; dir < DIRECTION_COUNT; dir++){
            int x = cell.x + DX[dir];
            int y = cell.y + DY[dir];
            int next = windowIndex(window, x, y);

            if((next < 0) || (distances[next] != UNREACHABLE) || !isFreeCell(state, x, y)){
                continue;
            }

            if((blocked != NULL) && (blocked->x == x) && (blocked->y == y)){
                continue;
            }

            distances[next] = distances[current] + 1;
            queue[tail++] = next;
        }
    }
}
