#ifndef MENU_SCREEN_H
#define MENU_SCREEN_H

#include <menuState.h>

/* Lee teclas de a una, sin eco. Si llega una señal de corte, restaura la terminal antes de salir. */
int openTerminal();

/* Deja la terminal como estaba. */
void closeTerminal();

/* Descarta las teclas que se hayan presionado hasta ahora. */
void discardKeys();

/* Dibuja el menú completo. */
void drawMenu(const MenuState *menu);

/* Muestra, debajo del resumen de una partida, cómo seguir y con qué semilla se jugó. */
void drawAfterGame(unsigned int seed);

#endif
