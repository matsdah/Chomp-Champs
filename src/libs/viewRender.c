#include <viewRender.h>
#include <theme.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <sys/wait.h>

/*
** viewRender.c -> dibuja el tablero, los puntajes y el resumen de procesos con caracteres y colores
** de terminal. Lo usan la vista y el master, para que toda la salida tenga el mismo estilo.
*/

/* Valor desde el que una celda libre se resalta. */
#define HIGH_VALUE 7

/* Largo máximo del detalle de un jugador en la tabla de puntajes. */
#define DETAIL_LEN 32

/* Ningún jugador tiene el turno: no se marcan celdas. */
#define NO_PLAYER (-1)

/* En false se omiten las secuencias de escape de los puntajes y del resumen. */
static bool colorsEnabled = true;

/* Un color por jugador, ordenados para que los primeros sean los más distintos entre sí. */
const char *PLAYER_COLORS[CANT_PLAYERS] = {
    "\033[38;5;110m",       /* Celeste. */
    "\033[38;5;108m",       /* Verde. */
    "\033[38;5;180m",       /* Arena. */
    "\033[38;5;134m",       /* Violeta. */
    "\033[38;5;80m",        /* Turquesa. */
    "\033[38;5;167m",       /* Rojo. */
    "\033[38;5;105m",       /* Lavanda. */
    "\033[38;5;100m",       /* Oliva. */
    "\033[38;5;77m"         /* Verde claro. */
};

void setColorsEnabled(bool enabled){
    colorsEnabled = enabled;
}

static const char *paint(const char *sequence){
    return colorsEnabled ? sequence : "";
}

static int writeEscapeSequence(const char *sequence){
    size_t total = strlen(sequence);
    size_t written = 0;

    while(written < total){
        ssize_t result = write(STDOUT_FILENO, sequence + written, total - written);

        if(result == -1){
            if(errno == EINTR){
                continue;
            }

            perror("Error escribiendo secuencia ANSI.");
            return -1;
        }
        written += (size_t)result;
    }

    return 0;
}

void enterAlternateScreen(){
    /* Pantalla alternativa, sin cursor y con el fondo de la vista. */
    writeEscapeSequence("\033[?1049h\033[?25l" THEME "\033[2J\033[H");
}

void leaveAlternateScreen(){
    writeEscapeSequence("\033[?1049l\033[?25h" RESET);
}

/* Indica si el jugador playerIndex está al lado de la celda. Con NO_PLAYER siempre es false. */
static bool isNextTo(const GameState *gameState, int playerIndex, size_t row, size_t col){
    if(playerIndex == NO_PLAYER){
        return false;
    }

    int dx = (int)col - gameState->players[playerIndex].x;
    int dy = (int)row - gameState->players[playerIndex].y;

    return (dx >= -1) && (dx <= 1) && (dy >= -1) && (dy <= 1);
}

static void printCell(FILE *out, const GameState *gameState, size_t row, size_t col, int turnPlayer){
    int value = BOARD_AT(gameState->board, gameState->width, row, col);

    if((value > 0) && isNextTo(gameState, turnPlayer, row, col)){
        fprintf(out, SELECTED "%s %d " THEME, PLAYER_COLORS[turnPlayer], value);
        return;
    }

    if(value > 0){
        fprintf(out, "%s %d ", (value >= HIGH_VALUE) ? BRIGHT : DIM, value);
        return;
    }

    /* Una celda capturada guarda el índice del jugador en negativo. */
    int owner = -value;

    if(owner >= gameState->playerCount){
        fprintf(out, DIM " ? ");
        return;
    }

    const Player *player = &gameState->players[owner];
    bool isHead = ((player->x == col) && (player->y == row));

    fprintf(out, "%s %s ", PLAYER_COLORS[owner], isHead ? HEAD_SYMBOL : TRAIL_SYMBOL);
}

static void printBoard(FILE *out, const GameState *gameState, int turnPlayer){
    for(size_t row = 0; row < gameState->height; row++){
        fprintf(out, " ");

        for(size_t col = 0; col < gameState->width; col++){
            printCell(out, gameState, row, col, turnPlayer);
        }

        fprintf(out, END_LINE "\n");
    }
}

/* Ordena los índices de los jugadores de mayor a menor puntaje. Los empates conservan su orden. */
static void sortByScore(const GameState *gameState, size_t order[]){
    for(size_t i = 0; i < gameState->playerCount; i++){
        size_t j = i;

        while((j > 0) && (gameState->players[order[j - 1]].score < gameState->players[i].score)){
            order[j] = order[j - 1];
            j--;
        }

        order[j] = i;
    }
}

static void printScores(FILE *out, const GameState *gameState, bool isFinal){
    size_t order[CANT_PLAYERS];
    sortByScore(gameState, order);

    unsigned int best = gameState->players[order[0]].score;
    bool isTie = ((gameState->playerCount > 1) && (gameState->players[order[1]].score == best));

    for(size_t i = 0; i < gameState->playerCount; i++){
        const Player *player = &gameState->players[order[i]];
        char detail[DETAIL_LEN];

        /* Al terminar nadie puede mover, así que marcar bloqueados no agrega información. */
        if(!isFinal && !player->isValid){
            snprintf(detail, sizeof(detail), "bloqueado");
        }else{
            if(player->invalidMoves > 0){
                snprintf(detail, sizeof(detail), "%u mov., %u inv.", player->validMoves, player->invalidMoves);
            }else{
                snprintf(detail, sizeof(detail), "%u mov.", player->validMoves);
            }
        }

        fprintf(out, "  %s%s %-*s", paint(PLAYER_COLORS[order[i]]), HEAD_SYMBOL, NAME_DIM - 1, player->name);
        fprintf(out, "%s %18s%s %8u", paint(DIM), detail, paint(BRIGHT), player->score);

        if(isFinal && (player->score == best)){
            fprintf(out, "  %s%s", paint(PLAYER_COLORS[order[i]]), isTie ? "empate" : "ganador");
        }

        /* En vivo, la última línea no baja: si el cuadro ocupa toda la terminal, la desplazaría. */
        fprintf(out, "%s%s", paint(END_LINE), (isFinal || (i + 1 < gameState->playerCount)) ? "\n" : "");
    }
}

/* En vivo se redibuja sobre el cuadro anterior: borrar la pantalla la haría parpadear. */
static void printFrame(FILE *out, const GameState *gameState, bool isFinal, int turnPlayer){
    fprintf(out, THEME "%s" END_LINE "\n", isFinal ? "" : "\033[H");
    printBoard(out, gameState, turnPlayer);
    fprintf(out, END_LINE "\n");
    printScores(out, gameState, isFinal);
}

void renderFrame(const GameState *gameState, bool isFinal){
    if(gameState == NULL){
        fprintf(stderr, "Error: gameState nulo en renderFrame.\n");
        return;
    }

    printFrame(stdout, gameState, isFinal, NO_PLAYER);
    printf("%s", isFinal ? END_LINE RESET "\n" : "\033[J");

    fflush(stdout);
}

void renderTurn(FILE *out, const GameState *gameState, int playerIndex, bool isBlocked){
    printFrame(out, gameState, false, playerIndex);
    fprintf(out, "\n" END_LINE "\n  %s" HEAD_SYMBOL " Tu turno, P%d   ", PLAYER_COLORS[playerIndex], playerIndex + 1);
    fprintf(out, "%s" END_LINE "\033[J", isBlocked ? ALERT "esa celda no está libre" : DIM "QWE AD ZXC o flechas");

    fflush(out);
}

void renderBlankLine(){
    printf("%s%s%s\n", paint(THEME), paint(END_LINE), paint(RESET));
}

void renderResults(const GameState *gameState){
    renderBlankLine();
    printf("%s", paint(THEME));
    printScores(stdout, gameState, true);
    renderBlankLine();
}

void renderProcessHeader(){
    printf("%s%s  Procesos%s%s\n", paint(THEME), paint(DIM), paint(END_LINE), paint(RESET));
}

void renderProcessExit(int playerIndex, const char *name, pid_t pid, int status){
    bool isPlayer = (playerIndex >= 0);
    bool exitedOk = (WIFEXITED(status) && (WEXITSTATUS(status) == 0));
    char pidText[DETAIL_LEN];
    char statusText[DETAIL_LEN];

    snprintf(pidText, sizeof(pidText), "pid %d", (int)pid);

    if(WIFSIGNALED(status)){
        snprintf(statusText, sizeof(statusText), "señal %d", WTERMSIG(status));
    }else{
        snprintf(statusText, sizeof(statusText), "estado %d", WEXITSTATUS(status));
    }

    printf("%s  %s%s %-*s", paint(THEME), paint(isPlayer ? PLAYER_COLORS[playerIndex] : BRIGHT), isPlayer ? HEAD_SYMBOL : VIEW_SYMBOL, NAME_DIM - 1, name);
    printf("%s %14s", paint(DIM), pidText);

    /* La ñ ocupa dos bytes y printf alinea por bytes: hace falta uno más de ancho. */
    printf("%s %*s", paint(exitedOk ? DIM : ALERT), WIFSIGNALED(status) ? 13 : 12, statusText);
    printf("%s%s\n", paint(END_LINE), paint(RESET));
}
