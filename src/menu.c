#include <aiCatalog.h>
#include <keyboard.h>
#include <menuScreen.h>
#include <menuState.h>
#include <viewRender.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/*
** menu.c -> permite elegir las IAs y las opciones de la partida, y ejecuta el master con ellas.
** El master no sabe que existe: recibe los mismos argumentos que desde la terminal.
*/

/* Largo de la ruta de un ejecutable: la carpeta más el nombre. */
#define BINARY_PATH_LEN (PATH_MAX + 32)

/* Largo de un unsigned int en string. */
#define U32_STR_LEN 11

/* Segundos sin jugadas válidas que se le permiten a un humano. El valor por defecto es corto para pensar. */
#define HUMAN_TIMEOUT "300"

/* Argumentos del master: el nombre, seis opciones con valor, -p, los jugadores y NULL. */
#define MAX_ARGS (1 + (6 * 2) + 1 + CANT_PLAYERS + 1)

/* Guarda en directory la carpeta de este ejecutable, donde también están los demás. */
static int findBinDirectory(char directory[PATH_MAX]){
    ssize_t length = readlink("/proc/self/exe", directory, PATH_MAX - 1);

    if(length == -1){
        perror("Error buscando la carpeta de los ejecutables");
        return -1;
    }

    directory[length] = '\0';
    *strrchr(directory, '/') = '\0';
    return 0;
}

static unsigned int randomSeed(){
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);

    return 1 + (((unsigned int)now.tv_sec ^ (unsigned int)now.tv_nsec) % 999999999u);
}

/* Reemplaza a este proceso por el master. Solo vuelve si falla. */
static void execMaster(const MenuState *menu, const char *directory, unsigned int seed){
    static char master[BINARY_PATH_LEN];
    static char view[BINARY_PATH_LEN];
    static char players[CANT_PLAYERS][BINARY_PATH_LEN];
    char width[U16_STR_LEN];
    char height[U16_STR_LEN];
    char delay[U32_STR_LEN];
    char seedText[U32_STR_LEN];

    snprintf(master, sizeof(master), "%s/master", directory);
    snprintf(view, sizeof(view), "%s/vista", directory);
    snprintf(width, sizeof(width), "%hu", BOARD_SIZES[menu->board].width);
    snprintf(height, sizeof(height), "%hu", BOARD_SIZES[menu->board].height);
    snprintf(delay, sizeof(delay), "%u", SPEEDS[menu->speed].delayMs);
    snprintf(seedText, sizeof(seedText), "%u", seed);

    char *args[MAX_ARGS] = {master, "-w", width, "-h", height, "-d", delay, "-s", seedText, "-v", view};
    int count = 0;

    while(args[count] != NULL){
        count++;
    }

    if(hasHumanPlayer(menu)){
        args[count++] = "-t";
        args[count++] = HUMAN_TIMEOUT;
    }

    args[count++] = "-p";

    for(int i = 0; i < menu->playerCount; i++){
        snprintf(players[i], sizeof(players[i]), "%s/%s", directory, AI_CATALOG[menu->ais[i]].binary);
        args[count++] = players[i];
    }

    execv(master, args);
    perror("Error ejecutando el master");
}

static void playGame(const MenuState *menu, const char *directory, unsigned int seed){
    struct sigaction ignore;
    struct sigaction previous;

    memset(&ignore, 0, sizeof(ignore));
    ignore.sa_handler = SIG_IGN;
    sigemptyset(&ignore.sa_mask);

    /* Ctrl+C llega a todos los procesos de la terminal: tiene que cortar la partida y no el menú. */
    sigaction(SIGINT, &ignore, &previous);

    pid_t pid = fork();

    if(pid == 0){
        /* Una señal ignorada sigue ignorada después de exec. */
        signal(SIGINT, SIG_DFL);
        execMaster(menu, directory, seed);
        _exit(1);
    }

    if(pid == -1){
        perror("Error creando el proceso del master");
    }else{
        while((waitpid(pid, NULL, 0) == -1) && (errno == EINTR));
    }

    sigaction(SIGINT, &previous, NULL);
}

/* Qué hacer cuando termina una partida. */
typedef enum {
    AFTER_GAME_MENU,
    AFTER_GAME_REMATCH,
    AFTER_GAME_QUIT
} AfterGame;

/* Espera a que se elija cómo seguir. */
static AfterGame askAfterGame(){
    while(true){
        switch(readKey(STDIN_FILENO)){
            case KEY_ENTER:
                return AFTER_GAME_MENU;
            case 'r':
            case 'R':
                return AFTER_GAME_REMATCH;
            case 'q':
            case 'Q':
            case KEY_EOF:
                return AFTER_GAME_QUIT;
            default:
                break;
        }
    }
}

int main(){
    char directory[PATH_MAX];

    if(!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)){
        fprintf(stderr, "Error: el menú necesita una terminal. Para jugar sin ella, usar bin/master.\n");
        return 1;
    }

    if((findBinDirectory(directory) == -1) || (openTerminal() == -1)){
        return 1;
    }

    MenuState menu = defaultMenuState();
    MenuAction action = MENU_STAY;

    enterAlternateScreen();

    while(action != MENU_QUIT){
        drawMenu(&menu);
        action = menuHandleKey(&menu, readKey(STDIN_FILENO));

        if(action == MENU_PLAY){
            unsigned int seed = (menu.seed == 0) ? randomSeed() : menu.seed;

            AfterGame next;

            leaveAlternateScreen();

            /* La revancha usa la misma semilla, así que repite el tablero. */
            do{
                playGame(&menu, directory, seed);
                discardKeys();
                drawAfterGame(seed);
                next = askAfterGame();
            }while(next == AFTER_GAME_REMATCH);

            if(next == AFTER_GAME_QUIT){
                closeTerminal();
                return 0;
            }

            enterAlternateScreen();
        }
    }

    leaveAlternateScreen();
    closeTerminal();
    return 0;
}
