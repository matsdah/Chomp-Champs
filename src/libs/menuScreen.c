#include <menuScreen.h>
#include <aiCatalog.h>
#include <keyboard.h>
#include <theme.h>
#include <viewRender.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

/*
** menuScreen.c -> prepara la terminal y dibuja el menú.
*/

/* Filas que suma el aviso de turno de un humano debajo de los puntajes. */
#define TURN_ROWS 2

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
    if(enableRawKeys(STDIN_FILENO, &originalTerminal) == -1){
        perror("Error configurando la terminal");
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

    return 0;
}

void closeTerminal(){
    tcsetattr(STDIN_FILENO, TCSANOW, &originalTerminal);
}

void discardKeys(){
    tcflush(STDIN_FILENO, TCIFLUSH);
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
            printf("Hasta %d jugadores. Pueden repetirse.", CANT_PLAYERS);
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
    int rows = BOARD_SIZES[menu->board].height + menu->playerCount + 2 + (hasHumanPlayer(menu) ? TURN_ROWS : 0);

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
    printf(THEME DIM "  Semilla %u   R revancha   Enter volver al menú   q salir" END_LINE RESET "\n", seed);
    fflush(stdout);
}
