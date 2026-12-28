/*
** compare.c -> enfrenta a las IAs en muchas partidas y muestra cuál juega mejor.
** Juega en memoria con las reglas de gameLogic.c, sin procesos ni delays. compare.sh lo compila
** renombrando el chooseMove de cada IA, porque acá conviven todas en un mismo ejecutable.
*/
#include <aiCatalog.h>
#include <gameLogic.h>
#include <shmState.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_WORKERS 4

typedef unsigned char (*ChooseMove)(const GameState *state, int myIndex);

unsigned char chooseRandom(const GameState *state, int myIndex);
unsigned char chooseGreedy(const GameState *state, int myIndex);
unsigned char chooseLookahead(const GameState *state, int myIndex);
unsigned char chooseAstar(const GameState *state, int myIndex);
unsigned char chooseTerritorial(const GameState *state, int myIndex);

/* Mismo orden que AI_CATALOG. */
static const ChooseMove STRATEGIES[AI_COUNT] = {chooseRandom, chooseGreedy, chooseLookahead, chooseAstar, chooseTerritorial};

/* Participantes de una partida, por posición inicial, y sus puntajes. */
typedef struct {
    int count;
    int ai[AI_COUNT];
    unsigned int score[AI_COUNT];
    unsigned int invalidMoves;
} Match;

static void playMatch(Match *match, unsigned short width, unsigned short height, unsigned int seed){
    GameState *state = calloc(1, stateGetSize(width, height));
    PlayerProcess processes[CANT_PLAYERS] = {0};    /* pipeFd >= 0: todos están en juego. */

    if(state == NULL){
        _exit(1);
    }

    state->width = width;
    state->height = height;
    state->playerCount = (unsigned char)match->count;
    initializeBoard(state, seed);
    placePlayers(state);

    checkGameOver(state, processes, 0, 0);

    for(int turn = 0; !state->gameOver; turn = (turn + 1) % match->count){
        if(!state->players[turn].isValid){
            continue;
        }

        unsigned char dir = STRATEGIES[match->ai[turn]](state, turn);

        if(validateMove(state, turn, dir)){
            applyMove(state, turn, dir);
        }else{
            match->invalidMoves++;
            state->players[turn].isValid = false;
            break;
        }

        checkGameOver(state, processes, 0, 0);
    }

    for(int i = 0; i < match->count; i++){
        match->score[i] = state->players[i].score;
    }

    free(state);
}

/* Juega todas las partidas repartidas en procesos. Cada una corre en su propio hijo: las IAs guardan estado. */
static void playAll(Match matches[], int count, unsigned short width, unsigned short height, const unsigned int seeds[]){
    int workers = (int)sysconf(_SC_NPROCESSORS_ONLN);
    workers = (workers > MAX_WORKERS) ? MAX_WORKERS : workers;

    for(int w = 0; w < workers; w++){
        if(fork() == 0){
            for(int i = w; i < count; i += workers){
                pid_t pid = fork();

                if(pid == 0){
                    playMatch(&matches[i], width, height, seeds[i]);
                    _exit(0);
                }

                waitpid(pid, NULL, 0);
            }
            _exit(0);
        }
    }

    while(wait(NULL) > 0);
}

static void *sharedAlloc(size_t size){
    void *memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);

    if(memory == MAP_FAILED){
        perror("mmap");
        exit(1);
    }

    return memory;
}

static unsigned int bestScore(const Match *match){
    unsigned int best = 0;

    for(int i = 0; i < match->count; i++){
        best = (match->score[i] > best) ? match->score[i] : best;
    }

    return best;
}

static unsigned int compareAllTogether(int games, unsigned short width, unsigned short height){
    Match *matches = sharedAlloc(sizeof(Match) * (size_t)games);
    unsigned int *seeds = malloc(sizeof(unsigned int) * (size_t)games);
    double points[AI_COUNT] = {0};
    int wins[AI_COUNT] = {0};
    unsigned int invalidMoves = 0;

    for(int g = 0; g < games; g++){
        matches[g].count = AI_COUNT;
        seeds[g] = (unsigned int)g + 1;

        /* Rota las posiciones iniciales, y cambia quién va detrás de quién. */
        int step = (g / AI_COUNT) % (AI_COUNT - 1) + 1;

        for(int i = 0; i < AI_COUNT; i++){
            matches[g].ai[i] = (g + (i * step)) % AI_COUNT;
        }
    }

    playAll(matches, games, width, height, seeds);

    for(int g = 0; g < games; g++){
        unsigned int best = bestScore(&matches[g]);
        invalidMoves += matches[g].invalidMoves;

        for(int i = 0; i < AI_COUNT; i++){
            points[matches[g].ai[i]] += matches[g].score[i];
            wins[matches[g].ai[i]] += (matches[g].score[i] == best);
        }
    }

    printf("\n  Todas juntas, tablero de %u x %u, %d partidas\n\n", width, height, games);
    printf("  %-14s %10s %10s\n", "", "puntaje", "victorias");

    for(int a = 0; a < AI_COUNT; a++){
        printf("  %-14s %10.1f %9.1f%%\n", AI_CATALOG[a].label, points[a] / games, 100.0 * wins[a] / games);
    }

    munmap(matches, sizeof(Match) * (size_t)games);
    free(seeds);
    return invalidMoves;
}

static unsigned int compareHeadToHead(int games, unsigned short width, unsigned short height){
    int pairs = (AI_COUNT * (AI_COUNT - 1)) / 2;
    int total = pairs * games;
    Match *matches = sharedAlloc(sizeof(Match) * (size_t)total);
    unsigned int *seeds = malloc(sizeof(unsigned int) * (size_t)total);
    double wins[AI_COUNT][AI_COUNT] = {{0}};
    unsigned int invalidMoves = 0;
    int m = 0;

    for(int a = 0; a < AI_COUNT; a++){
        for(int b = a + 1; b < AI_COUNT; b++){
            for(int g = 0; g < games; g++, m++){
                /* Cada tablero se juega dos veces, cambiando de lugar. */
                matches[m].count = 2;
                matches[m].ai[g % 2] = a;
                matches[m].ai[1 - (g % 2)] = b;
                seeds[m] = (unsigned int)(g / 2) + 1;
            }
        }
    }

    playAll(matches, total, width, height, seeds);

    for(int i = 0; i < total; i++){
        const Match *match = &matches[i];
        invalidMoves += match->invalidMoves;
        double first = (match->score[0] == match->score[1]) ? 0.5 : (match->score[0] > match->score[1]);
        wins[match->ai[0]][match->ai[1]] += first;
        wins[match->ai[1]][match->ai[0]] += 1 - first;
    }

    printf("\n  Mano a mano, tablero de %u x %u, %d partidas por cruce\n", width, height, games);
    printf("  Porcentaje que gana la IA de la fila (un empate cuenta la mitad)\n\n  %-14s", "");

    for(int b = 0; b < AI_COUNT; b++){
        printf(" %12s", AI_CATALOG[b].label);
    }
    printf("\n");

    for(int a = 0; a < AI_COUNT; a++){
        printf("  %-14s", AI_CATALOG[a].label);

        for(int b = 0; b < AI_COUNT; b++){
            if(a == b){
                printf(" %12s", "-");
            }else{
                printf(" %11.0f%%", 100.0 * wins[a][b] / games);
            }
        }
        printf("\n");
    }

    munmap(matches, sizeof(Match) * (size_t)total);
    free(seeds);
    return invalidMoves;
}

int main(int argc, char *argv[]){
    int games = (argc > 1) ? atoi(argv[1]) : 500;

    if(games < 2){
        fprintf(stderr, "Uso: %s [partidas]\n", argv[0]);
        return 1;
    }

    setvbuf(stdout, NULL, _IONBF, 0);       /* Los hijos no tienen que heredar texto sin escribir. */

    unsigned int invalidMoves = compareAllTogether(games, 14, 10);
    invalidMoves += compareAllTogether(games, 30, 20);
    invalidMoves += compareHeadToHead(games, 14, 10);
    printf("\n");

    if(invalidMoves > 0){
        fprintf(stderr, "Error: hubo %u movimientos inválidos.\n", invalidMoves);
        return 1;
    }

    return 0;
}
