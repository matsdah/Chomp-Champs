#include <scoreChart.h>
#include <theme.h>
#include <viewRender.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** scoreChart.c -> guarda los puntajes de la partida y los dibuja como un gráfico de líneas.
** Cada carácter muestra dos píxeles, uno arriba del otro, con medios bloques.
*/

#define CHART_COLUMNS 40
#define CHART_ROWS 8
#define PIXEL_ROWS (CHART_ROWS * 2)

/* Píxel sin ninguna línea. */
#define EMPTY (-1)

#define INITIAL_CAPACITY 256

/* Largo máximo del texto del eje horizontal. */
#define AXIS_LEN 32

void recordScores(ScoreHistory *history, const GameState *gameState){
    ScoreSample sample = {0};

    for(int i = 0; i < gameState->playerCount; i++){
        sample.move += gameState->players[i].validMoves;
        sample.scores[i] = gameState->players[i].score;
    }

    if((history->count > 0) && (history->samples[history->count - 1].move == sample.move)){
        return;
    }

    if(history->count == history->capacity){
        size_t capacity = (history->capacity == 0) ? INITIAL_CAPACITY : history->capacity * 2;
        ScoreSample *samples = realloc(history->samples, capacity * sizeof(ScoreSample));

        /* Sin memoria se pierde detalle del gráfico, pero la partida sigue. */
        if(samples == NULL){
            return;
        }

        history->samples = samples;
        history->capacity = capacity;
    }

    history->samples[history->count++] = sample;
}

/* Puntaje de un jugador en la jugada move, que está entre los registros before y after. */
static unsigned int scoreBetween(const ScoreSample *before, const ScoreSample *after, int player, unsigned int move){
    if(after->move == before->move){
        return after->scores[player];
    }

    double progress = (double)(move - before->move) / (after->move - before->move);

    return before->scores[player] + (unsigned int)(progress * (after->scores[player] - before->scores[player]));
}

/* Traza las líneas. La fila 0 es la de más arriba. */
static void plotScores(const ScoreHistory *history, const GameState *gameState, const size_t order[], unsigned int maxScore, int pixels[PIXEL_ROWS][CHART_COLUMNS]){
    unsigned int lastMove = history->samples[history->count - 1].move;
    int previousRow[CANT_PLAYERS];
    size_t next = 0;        /* Primer registro que no es anterior a la jugada de la columna. */

    for(int col = 0; col < CHART_COLUMNS; col++){
        unsigned int move = (unsigned int)(((unsigned long long)lastMove * col) / (CHART_COLUMNS - 1));

        while(history->samples[next].move < move){
            next++;
        }

        const ScoreSample *after = &history->samples[next];
        const ScoreSample *before = (next > 0) ? after - 1 : after;

        /* Del último al primero, para que el que va ganando al final quede por encima. */
        for(int i = gameState->playerCount - 1; i >= 0; i--){
            int player = (int)order[i];
            unsigned int score = scoreBetween(before, after, player, move);
            int row = PIXEL_ROWS - 1 - (int)((((unsigned long long)score * (PIXEL_ROWS - 1)) + (maxScore / 2)) / maxScore);

            pixels[row][col] = player;

            /* Une con la columna anterior si subió más de una fila. */
            for(int between = row + 1; (col > 0) && (between < previousRow[player]); between++){
                pixels[between][col] = player;
            }

            previousRow[player] = row;
        }
    }
}

/* PLAYER_COLORS tiene colores de texto (38;5;n). Los de fondo son iguales, pero con 48. */
static void setBackground(int player){
    printf("\033[48;%s", PLAYER_COLORS[player] + strlen("\033[38;"));
}

static void printPixels(int top, int bottom){
    if((top == EMPTY) && (bottom == EMPTY)){
        printf(" ");
    }else if(top == bottom){
        printf("%s█", PLAYER_COLORS[top]);
    }else if(top == EMPTY){
        printf("%s▄", PLAYER_COLORS[bottom]);
    }else if(bottom == EMPTY){
        printf("%s▀", PLAYER_COLORS[top]);
    }else{
        setBackground(bottom);
        printf("%s▀" THEME, PLAYER_COLORS[top]);
    }
}

void renderScoreChart(const ScoreHistory *history, const GameState *gameState){
    int pixels[PIXEL_ROWS][CHART_COLUMNS];
    size_t order[CANT_PLAYERS];
    char moves[AXIS_LEN];

    if((history->count == 0) || (history->samples[history->count - 1].move == 0)){
        return;
    }

    for(int row = 0; row < PIXEL_ROWS; row++){
        for(int col = 0; col < CHART_COLUMNS; col++){
            pixels[row][col] = EMPTY;
        }
    }

    sortByScore(gameState, order);

    /* El máximo sale de los registros y no de gameState: si faltó memoria, el último no es el final. */
    const ScoreSample *last = &history->samples[history->count - 1];
    unsigned int maxScore = 0;

    for(int i = 0; i < gameState->playerCount; i++){
        maxScore = (last->scores[i] > maxScore) ? last->scores[i] : maxScore;
    }

    plotScores(history, gameState, order, maxScore, pixels);

    renderBlankLine();
    printf(THEME DIM "  Puntaje por jugada" END_LINE "\n");

    for(int row = 0; row < CHART_ROWS; row++){
        printf(DIM);

        if(row == 0){
            printf("  %6u ", maxScore);
        }else{
            printf("  %6s ", (row == CHART_ROWS - 1) ? "0" : "");
        }

        for(int col = 0; col < CHART_COLUMNS; col++){
            printPixels(pixels[row * 2][col], pixels[(row * 2) + 1][col]);
        }

        printf(END_LINE "\n");
    }

    snprintf(moves, sizeof(moves), "%u jugadas", last->move);
    printf(DIM "  %6s 0%*s" END_LINE RESET "\n", "", CHART_COLUMNS - 1, moves);
}

void freeScoreHistory(ScoreHistory *history){
    free(history->samples);
    history->samples = NULL;
    history->count = 0;
    history->capacity = 0;
}
