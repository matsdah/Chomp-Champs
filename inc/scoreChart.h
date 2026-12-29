#ifndef SCORE_CHART_H
#define SCORE_CHART_H

#include <structures.h>

/* Puntajes de todos los jugadores después de cierta cantidad de jugadas válidas. */
typedef struct {
    unsigned int move;
    unsigned int scores[CANT_PLAYERS];
} ScoreSample;

/* Puntajes a lo largo de la partida. Se inicializa en cero. */
typedef struct {
    ScoreSample *samples;
    size_t count;
    size_t capacity;
} ScoreHistory;

/* Agrega los puntajes actuales, si hubo jugadas desde la última vez. */
void recordScores(ScoreHistory *history, const GameState *gameState);

/* Dibuja la evolución de los puntajes hasta el último registro. Si no hubo jugadas no dibuja nada. */
void renderScoreChart(const ScoreHistory *history, const GameState *gameState);

/* Libera la memoria de los registros. */
void freeScoreHistory(ScoreHistory *history);

#endif
