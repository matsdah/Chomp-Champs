#ifndef VIEW_RENDER_H
#define VIEW_RENDER_H

#include <structures.h>

/* Entra al buffer alternativo de pantalla y oculta el cursor. */
void enterAlternateScreen();

/* Sale del buffer alternativo de pantalla y restaura el cursor. */
void leaveAlternateScreen();

/*
** Dibuja el tablero y los puntajes. Con isFinal en false redibuja sobre el cuadro anterior;
** en true lo imprime a continuación de lo que haya en la terminal y marca al ganador.
*/
void renderFrame(const GameState *gameState, bool isFinal);

#endif
