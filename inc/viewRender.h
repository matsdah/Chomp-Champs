#ifndef VIEW_RENDER_H
#define VIEW_RENDER_H

#include <structures.h>
#include <stdio.h>

/* Entra al buffer alternativo de pantalla y oculta el cursor. */
void enterAlternateScreen();

/* Sale del buffer alternativo de pantalla y restaura el cursor. */
void leaveAlternateScreen();

/*
** Dibuja el tablero y los puntajes. Con isFinal en false redibuja sobre el cuadro anterior;
** en true lo imprime a continuación de lo que haya en la terminal y marca al ganador.
*/
void renderFrame(const GameState *gameState, bool isFinal);

/*
** Redibuja el cuadro en vivo sobre out, con las celdas a las que puede ir el jugador playerIndex
** marcadas y una línea que le indica que es su turno. isBlocked avisa que eligió una celda ocupada.
*/
void renderTurn(FILE *out, const GameState *gameState, int playerIndex, bool isBlocked);

/* Activa o desactiva los colores de las funciones de abajo, para cuando la salida no es una terminal. */
void setColorsEnabled(bool enabled);

/* Imprime solo la tabla de puntajes finales, sin el tablero. */
void renderResults(const GameState *gameState);

/* Imprime el título del resumen de procesos. */
void renderProcessHeader();

/* Imprime cómo terminó un proceso (status de waitpid). playerIndex es -1 para la vista. */
void renderProcessExit(int playerIndex, const char *name, pid_t pid, int status);

/* Imprime una línea vacía con el fondo de la vista. */
void renderBlankLine();

#endif
