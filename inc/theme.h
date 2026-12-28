#ifndef THEME_H
#define THEME_H

/*
** Estilo común de la vista, el resumen del master y el menú. Usar solo caracteres de ancho simple:
** el ancho de los emojis varía entre terminales y desalinea las filas.
*/

/* Fondo y texto base. */
#define THEME "\033[0m\033[48;5;234m\033[38;5;250m"
#define RESET "\033[0m"

/* Fondo de la fila elegida en el menú. */
#define SELECTED "\033[48;5;237m"

/* Texto secundario y texto resaltado. */
#define DIM "\033[38;5;244m"
#define BRIGHT "\033[38;5;252m"

/* Errores y advertencias. */
#define ALERT "\033[38;5;167m"

/* Completa la línea con el color de fondo y borra restos de lo que hubiera antes. */
#define END_LINE "\033[K"

#define HEAD_SYMBOL "◆"         /* Jugador, y su posición en el tablero. */
#define TRAIL_SYMBOL "•"        /* Celda capturada por un jugador. */
#define VIEW_SYMBOL "◇"         /* Proceso de la vista en el resumen. */

/* Un color por jugador, hasta CANT_PLAYERS. */
extern const char *PLAYER_COLORS[];

#endif
