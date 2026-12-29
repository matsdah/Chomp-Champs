#include <playerAI.h>
#include <directions.h>
#include <keyboard.h>
#include <viewRender.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/*
** humano.c -> jugador manejado desde el teclado. En su turno marca las celdas a las que puede ir.
** Usa /dev/tty porque su salida estándar es el pipe al master. Dibuja sin pisarse con la vista: ella
** termina cada cuadro antes de que el master habilite el turno, y no dibuja otro hasta la jugada.
*/

/* Cada cuánto revisa si la partida terminó mientras espera una tecla. */
#define GAME_CHECK_MS 100

/* Dirección de cada tecla, o -1. Las letras rodean a la S como las celdas al jugador. */
static int keyDirection(int key){
    switch(key){
        case 'w': case 'W': case KEY_UP:    return 0;
        case 'e': case 'E':                 return 1;
        case 'd': case 'D': case KEY_RIGHT: return 2;
        case 'c': case 'C':                 return 3;
        case 'x': case 'X': case KEY_DOWN:  return 4;
        case 'z': case 'Z':                 return 5;
        case 'a': case 'A': case KEY_LEFT:  return 6;
        case 'q': case 'Q':                 return 7;
        default:                            return -1;
    }
}

/* Espera una tecla. Devuelve KEY_EOF si la partida terminó o si el master ya no existe. */
static int waitKey(int terminal){
    struct pollfd inputs[] = {
        {.fd = terminal, .events = POLLIN},
        {.fd = STDOUT_FILENO, .events = 0}      /* Avisa con POLLERR si nadie lee el pipe. */
    };

    while(true){
        int ready = poll(inputs, 2, GAME_CHECK_MS);

        if((ready == -1) && (errno != EINTR)){
            return KEY_EOF;
        }

        if(((ready > 0) && (inputs[1].revents != 0)) || isGameOver()){
            return KEY_EOF;
        }

        if((ready > 0) && (inputs[0].revents != 0)){
            return readKey(terminal);
        }
    }
}

/* Lee teclas hasta que una lleve a una celda libre. */
static unsigned char askMove(const GameState *state, int myIndex, int terminal, FILE *screen){
    const Player *me = &state->players[myIndex];

    renderTurn(screen, state, myIndex, false);

    while(true){
        int key = waitKey(terminal);

        if(key == KEY_EOF){
            return NO_MOVE;
        }

        int dir = keyDirection(key);

        if(dir == -1){
            continue;
        }

        if(isFreeCell(state, me->x + DX[dir], me->y + DY[dir])){
            return (unsigned char)dir;
        }

        renderTurn(screen, state, myIndex, true);
    }
}

unsigned char chooseMove(const GameState *state, int myIndex){
    static int terminal = -1;
    static FILE *screen = NULL;
    struct termios original;

    if(screen == NULL){
        terminal = open("/dev/tty", O_RDWR | O_CLOEXEC);

        if((terminal == -1) || ((screen = fdopen(terminal, "w")) == NULL)){
            fprintf(stderr, "Error: el jugador humano necesita una terminal.\n");
            return NO_MOVE;
        }

        /* Ctrl+C corta al master, que avisa con gameOver. Así siempre se restaura la terminal. */
        signal(SIGINT, SIG_IGN);
    }

    /* Solo durante el turno: puede haber otro humano usando la misma terminal. */
    if(enableRawKeys(terminal, &original) == -1){
        perror("Error configurando la terminal");
        return NO_MOVE;
    }

    /* Lo que se presionó antes de ver el tablero actual no cuenta como jugada. */
    tcflush(terminal, TCIFLUSH);

    unsigned char move = askMove(state, myIndex, terminal, screen);

    tcsetattr(terminal, TCSANOW, &original);
    return move;
}
