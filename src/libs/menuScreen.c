#include <menuScreen.h>
#include <aiCatalog.h>
#include <theme.h>
#include <viewRender.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

/*
** menuScreen.c -> lee el teclado y dibuja el menú.
*/

#define ESCAPE 27
#define DELETE 127

/* Una flecha llega como varios bytes seguidos. Pasado este tiempo, se considera un Escape suelto. */
#define ESCAPE_WAIT_MS 50

/* Ancho de la tabla de puntajes de la vista. */
#define SCORES_WIDTH 47

#define TEXT_LEN 64

static struct termios originalTerminal;

static void restoreAndExit(int sig){
    leaveAlternateScreen();
    closeTerminal();
    _exit(128 + sig);
}

/* Solo sirve para interrumpir read, así el menú se vuelve a dibujar. */
static void onResize(int sig){
    (void)sig;
}

int openTerminal(){
    if(tcgetattr(STDIN_FILENO, &originalTerminal) == -1){
        perror("Error en tcgetattr");
        return -1;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);

    sa.sa_handler = restoreAndExit;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);

    sa.sa_handler = onResize;
    sigaction(SIGWINCH, &sa, NULL);

    struct termios raw = originalTerminal;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    raw.c_cc[VSUSP] = _POSIX_VDISABLE;      /* Ctrl+Z dejaría la terminal sin cursor ni eco. */

    if(tcsetattr(STDIN_FILENO, TCSANOW, &raw) == -1){
        perror("Error en tcsetattr");
        return -1;
    }

    return 0;
}

void closeTerminal(){
    tcsetattr(STDIN_FILENO, TCSANOW, &originalTerminal);
}

void discardKeys(){
    tcflush(STDIN_FILENO, TCIFLUSH);
}

/* Lee el próximo byte de una secuencia de escape, o -1 si no llega enseguida. */
static int readSequenceByte(){
    struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};
    unsigned char byte;

    if((poll(&input, 1, ESCAPE_WAIT_MS) != 1) || (read(STDIN_FILENO, &byte, 1) != 1)){
        return -1;
    }

    return byte;
}

static int readEscapeSequence(){
    int byte = readSequenceByte();

    if((byte != '[') && (byte != 'O')){
        return KEY_NONE;
    }

    /* Saltea los parámetros, por ejemplo los de Ctrl+flecha. */
    do{
        byte = readSequenceByte();
    }while(((byte >= '0') && (byte <= '9')) || (byte == ';'));

    switch(byte){
        case 'A': return KEY_UP;
        case 'B': return KEY_DOWN;
        case 'C': return KEY_RIGHT;
        case 'D': return KEY_LEFT;
        default: return KEY_NONE;
    }
}

int readKey(){
    unsigned char byte;
    ssize_t result = read(STDIN_FILENO, &byte, 1);

    if(result == 0){
        return KEY_EOF;
    }

    if(result == -1){
        return (errno == EINTR) ? KEY_NONE : KEY_EOF;
    }

    switch(byte){
        case ESCAPE: return readEscapeSequence();
        case '\r':
        case '\n': return KEY_ENTER;
        case '\b':
        case DELETE: return KEY_BACKSPACE;
        default: return byte;
    }
}

/* Dibuja una opción. Las flechas indican que la fila elegida se puede cambiar. */
static void drawOption(const char *label, const char *value, bool isSelected){
    printf("%s  %-16s%s%s%s" END_LINE THEME "\n", isSelected ? SELECTED : "", label,
           isSelected ? DIM "‹ " BRIGHT : "  ", value, isSelected ? DIM " ›" : "");
}

static void drawPlayer(const MenuState *menu, int index){
    bool isSelected = (menu->selected == index);

    printf("%s  %s" HEAD_SYMBOL " P%-13d%s%s%s" END_LINE THEME "\n", isSelected ? SELECTED : "", PLAYER_COLORS[index], index + 1,
           isSelected ? DIM "‹ " BRIGHT : THEME "  ", AI_CATALOG[menu->ais[index]].label, isSelected ? DIM " ›" : "");
}

static void drawRow(const MenuState *menu, int index){
    bool isSelected = (menu->selected == index);
    char value[TEXT_LEN];

    switch(menuRowAt(menu, index)){
        case ROW_PLAYER:
            drawPlayer(menu, index);
            break;
        case ROW_ADD_PLAYER:
            printf("%s    + agregar jugador" END_LINE THEME "\n", isSelected ? SELECTED BRIGHT : DIM);
            break;
        case ROW_BOARD:
            printf(END_LINE "\n");
            snprintf(value, sizeof(value), "%d × %d", BOARD_SIZES[menu->board].width, BOARD_SIZES[menu->board].height);
            drawOption("Tablero", value, isSelected);
            break;
        case ROW_SPEED:
            drawOption("Velocidad", SPEEDS[menu->speed].label, isSelected);
            break;
        case ROW_SEED:
            snprintf(value, sizeof(value), "%u", menu->seed);
            drawOption("Semilla", (menu->seed == 0) ? "Al azar" : value, isSelected);
            break;
    }
}

/* Explica la fila elegida. */
static void drawHint(const MenuState *menu){
    printf(DIM "  ");

    switch(menuRowAt(menu, menu->selected)){
        case ROW_PLAYER:
            printf("%s", AI_CATALOG[menu->ais[menu->selected]].description);
            break;
        case ROW_ADD_PLAYER:
            printf("Hasta %d jugadores. Pueden repetir IA.", CANT_PLAYERS);
            break;
        case ROW_BOARD:
            printf("Columnas × filas.");
            break;
        case ROW_SPEED:
            printf("Un movimiento cada %u ms.", SPEEDS[menu->speed].delayMs);
            break;
        case ROW_SEED:
            printf("Con la misma semilla se repite la partida. También se puede escribir.");
            break;
    }

    printf(END_LINE "\n");
}

/* Avisa si la partida elegida no entra en la terminal. */
static void drawSizeWarning(const MenuState *menu){
    struct winsize terminal;
    int columns = (3 * BOARD_SIZES[menu->board].width) + 1;
    int rows = BOARD_SIZES[menu->board].height + menu->playerCount + 2;

    columns = (columns < SCORES_WIDTH) ? SCORES_WIDTH : columns;

    if((ioctl(STDOUT_FILENO, TIOCGWINSZ, &terminal) == 0) && (terminal.ws_col > 0) && (terminal.ws_row > 0)
       && ((columns > terminal.ws_col) || (rows > terminal.ws_row))){
        printf(ALERT "  No entra en esta terminal: necesita %d × %d y tiene %d × %d.", columns, rows, terminal.ws_col, terminal.ws_row);
    }

    printf(END_LINE "\n");
}

void drawMenu(const MenuState *menu){
    /* Se dibuja sobre lo anterior, sin borrar la pantalla, para que no parpadee. */
    printf(THEME "\033[H" END_LINE "\n" BRIGHT "  ChompChamps" END_LINE "\n" END_LINE "\n" DIM "  Jugadores" END_LINE THEME "\n");

    for(int i = 0; i < menuRowCount(menu); i++){
        drawRow(menu, i);
    }

    printf(END_LINE "\n");
    drawHint(menu);
    drawSizeWarning(menu);
    printf(DIM "  ↑↓ elegir   ←→ cambiar   x quitar   Enter %s   q salir" END_LINE "\033[J",
           (menuRowAt(menu, menu->selected) == ROW_ADD_PLAYER) ? "agregar" : "jugar");

    fflush(stdout);
}

void drawAfterGame(unsigned int seed){
    printf(THEME DIM "  Semilla %u   Enter volver al menú   q salir" END_LINE RESET "\n", seed);
    fflush(stdout);
}
