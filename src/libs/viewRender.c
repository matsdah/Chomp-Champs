#include <viewRender.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <sys/wait.h>

/*
** viewRender.c -> dibuja el tablero, los puntajes y el resumen de procesos con caracteres y colores
** de terminal. Lo usan la vista y el master, para que toda la salida tenga el mismo estilo.
*/

/* Fondo y texto base de la vista. */
#define THEME "\033[0m\033[48;5;234m\033[38;5;250m"
#define RESET "\033[0m"

/* Texto secundario: celdas de poco valor y detalles de los puntajes. */
#define DIM "\033[38;5;244m"
#define BRIGHT "\033[38;5;252m"

/* Procesos que terminaron con error o por una señal. */
#define ALERT "\033[38;5;167m"

/* Completa la línea con el color de fondo y borra restos del cuadro anterior. */
#define END_LINE "\033[K"

/* Valor desde el que una celda libre se resalta. */
#define HIGH_VALUE 7

/* Largo máximo del detalle de un jugador en la tabla de puntajes. */
#define DETAIL_LEN 32

static const char *HEAD_SYMBOL = "◆";       /* Posición actual de un jugador. */
static const char *TRAIL_SYMBOL = "•";      /* Celda capturada por un jugador. */
static const char *VIEW_SYMBOL = "◇";       /* Proceso de la vista en el resumen. */

/* En false se omiten las secuencias de escape de los puntajes y del resumen. */
static bool colorsEnabled = true;

/* Un color por jugador, ordenados para que los primeros sean los más distintos entre sí. */
static const char *PLAYER_COLORS[CANT_PLAYERS] = {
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

static void printCell(const GameState *gameState, size_t row, size_t col){
    int value = BOARD_AT(gameState->board, gameState->width, row, col);

    if(value > 0){
        printf("%s %d ", (value >= HIGH_VALUE) ? BRIGHT : DIM, value);
        return;
    }

    /* Una celda capturada guarda el índice del jugador en negativo. */
    int owner = -value;

    if(owner >= gameState->playerCount){
        printf(DIM " ? ");
        return;
    }

    const Player *player = &gameState->players[owner];
    bool isHead = ((player->x == col) && (player->y == row));

    printf("%s %s ", PLAYER_COLORS[owner], isHead ? HEAD_SYMBOL : TRAIL_SYMBOL);
}

static void printBoard(const GameState *gameState){
    for(size_t row = 0; row < gameState->height; row++){
        printf(" ");

        for(size_t col = 0; col < gameState->width; col++){
            printCell(gameState, row, col);
        }

        printf(END_LINE "\n");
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

static void printScores(const GameState *gameState, bool isFinal){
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

        printf("  %s%s %-*s", paint(PLAYER_COLORS[order[i]]), HEAD_SYMBOL, NAME_DIM - 1, player->name);
        printf("%s %18s%s %8u", paint(DIM), detail, paint(BRIGHT), player->score);

        if(isFinal && (player->score == best)){
            printf("  %s%s", paint(PLAYER_COLORS[order[i]]), isTie ? "empate" : "ganador");
        }

        /* En vivo, la última línea no baja: si el cuadro ocupa toda la terminal, la desplazaría. */
        printf("%s%s", paint(END_LINE), (isFinal || (i + 1 < gameState->playerCount)) ? "\n" : "");
    }
}

void renderFrame(const GameState *gameState, bool isFinal){
    if(gameState == NULL){
        fprintf(stderr, "Error: gameState nulo en renderFrame.\n");
        return;
    }

    /* En vivo se redibuja sobre el cuadro anterior: borrar la pantalla la haría parpadear. */
    printf(THEME "%s" END_LINE "\n", isFinal ? "" : "\033[H");
    printBoard(gameState);
    printf(END_LINE "\n");
    printScores(gameState, isFinal);
    printf("%s", isFinal ? END_LINE RESET "\n" : "\033[J");

    fflush(stdout);
}

void renderBlankLine(){
    printf("%s%s%s\n", paint(THEME), paint(END_LINE), paint(RESET));
}

void renderResults(const GameState *gameState){
    renderBlankLine();
    printf("%s", paint(THEME));
    printScores(gameState, true);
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
