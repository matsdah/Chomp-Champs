#ifndef MENU_STATE_H
#define MENU_STATE_H

#include <structures.h>

/* Teclas especiales. Las demás se representan con su carácter. */
enum {
    KEY_NONE = 256,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_ENTER,
    KEY_BACKSPACE,
    KEY_EOF
};

/* Qué representa cada fila del menú. */
typedef enum {
    ROW_PLAYER,
    ROW_ADD_PLAYER,
    ROW_BOARD,
    ROW_SPEED,
    ROW_SEED
} MenuRow;

/* Qué hacer después de procesar una tecla. */
typedef enum {
    MENU_STAY,
    MENU_PLAY,
    MENU_QUIT
} MenuAction;

typedef struct {
    unsigned short width;
    unsigned short height;
} BoardSize;

typedef struct {
    const char *label;
    unsigned int delayMs;
} Speed;

/* Opciones elegidas. */
typedef struct {
    int ais[CANT_PLAYERS];              /* Índice en AI_CATALOG de cada jugador. */
    int playerCount;
    int board;                          /* Índice en BOARD_SIZES. */
    int speed;                          /* Índice en SPEEDS. */
    unsigned int seed;                  /* 0 es al azar. */
    int selected;                       /* Fila elegida. */
} MenuState;

extern const BoardSize BOARD_SIZES[];
extern const Speed SPEEDS[];

/* Opciones con las que arranca el menú. */
MenuState defaultMenuState();

/* Cantidad de filas elegibles. Depende de la cantidad de jugadores. */
int menuRowCount(const MenuState *menu);

/* Tipo de la fila index. Las primeras playerCount filas son los jugadores, en orden. */
MenuRow menuRowAt(const MenuState *menu, int index);

/* Aplica una tecla sobre las opciones. */
MenuAction menuHandleKey(MenuState *menu, int key);

#endif
