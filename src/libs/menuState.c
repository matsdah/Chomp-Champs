#include <menuState.h>
#include <aiCatalog.h>
#include <keyboard.h>

/*
** menuState.c -> opciones del menú y cómo las cambia cada tecla. No lee ni dibuja nada.
*/

const BoardSize BOARD_SIZES[] = {{10, 10}, {14, 10}, {20, 15}, {30, 20}};
const Speed SPEEDS[] = {{"Lenta", 400}, {"Normal", 150}, {"Rápida", 40}, {"Instantánea", 1}};

#define BOARD_SIZE_COUNT ((int)(sizeof(BOARD_SIZES) / sizeof(BOARD_SIZES[0])))
#define SPEED_COUNT ((int)(sizeof(SPEEDS) / sizeof(SPEEDS[0])))

/* La semilla tiene hasta 9 dígitos. */
#define MAX_SEED 999999999u

/* Filas que siguen a las de jugadores: tablero, velocidad y semilla. */
#define OPTION_ROWS 3

MenuState defaultMenuState(){
    MenuState menu = {
        .ais = {1, 3, 4},               /* Greedy, A* y Territorial. */
        .playerCount = 3,
        .board = 1,
        .speed = 1,
        .seed = 0,
        .selected = 0
    };

    return menu;
}

bool hasHumanPlayer(const MenuState *menu){
    for(int i = 0; i < menu->playerCount; i++){
        if(menu->ais[i] == HUMAN_INDEX){
            return true;
        }
    }

    return false;
}

static bool canAddPlayer(const MenuState *menu){
    return (menu->playerCount < CANT_PLAYERS);
}

int menuRowCount(const MenuState *menu){
    return menu->playerCount + (canAddPlayer(menu) ? 1 : 0) + OPTION_ROWS;
}

MenuRow menuRowAt(const MenuState *menu, int index){
    if(index < menu->playerCount){
        return ROW_PLAYER;
    }

    index -= menu->playerCount;

    if(canAddPlayer(menu)){
        if(index == 0){
            return ROW_ADD_PLAYER;
        }
        index--;
    }

    return (MenuRow)(ROW_BOARD + index);
}

/* Avanza step posiciones en una lista circular de count elementos. */
static int cycle(int current, int step, int count){
    return (current + step + count) % count;
}

/* Agrega un jugador con la IA que sigue a la del último y lo deja elegido. Nunca es un humano. */
static void addPlayer(MenuState *menu){
    int last = menu->ais[menu->playerCount - 1];

    menu->ais[menu->playerCount] = cycle(last, 1, AI_COUNT);
    menu->selected = menu->playerCount;
    menu->playerCount++;
}

/* Quita al jugador elegido. Siempre queda al menos uno. */
static void removePlayer(MenuState *menu){
    if(menu->playerCount == 1){
        return;
    }

    for(int i = menu->selected; i + 1 < menu->playerCount; i++){
        menu->ais[i] = menu->ais[i + 1];
    }

    menu->playerCount--;
}

static void changeOption(MenuState *menu, int step){
    switch(menuRowAt(menu, menu->selected)){
        case ROW_PLAYER:
            menu->ais[menu->selected] = cycle(menu->ais[menu->selected], step, CATALOG_COUNT);
            break;
        case ROW_BOARD:
            menu->board = cycle(menu->board, step, BOARD_SIZE_COUNT);
            break;
        case ROW_SPEED:
            menu->speed = cycle(menu->speed, step, SPEED_COUNT);
            break;
        case ROW_SEED:
            if((step > 0) && (menu->seed < MAX_SEED)){
                menu->seed++;
            }
            if((step < 0) && (menu->seed > 0)){
                menu->seed--;
            }
            break;
        case ROW_ADD_PLAYER:
            break;
    }
}

static void typeSeedDigit(MenuState *menu, unsigned int digit){
    if(menu->seed <= (MAX_SEED - digit) / 10){
        menu->seed = (menu->seed * 10) + digit;
    }
}

MenuAction menuHandleKey(MenuState *menu, int key){
    MenuRow row = menuRowAt(menu, menu->selected);

    switch(key){
        case KEY_UP:
            menu->selected = cycle(menu->selected, -1, menuRowCount(menu));
            break;
        case KEY_DOWN:
            menu->selected = cycle(menu->selected, 1, menuRowCount(menu));
            break;
        case KEY_LEFT:
            changeOption(menu, -1);
            break;
        case KEY_RIGHT:
            changeOption(menu, 1);
            break;
        case KEY_ENTER:
            if(row != ROW_ADD_PLAYER){
                return MENU_PLAY;
            }
            addPlayer(menu);
            break;
        case KEY_BACKSPACE:
            if(row == ROW_SEED){
                menu->seed /= 10;
            }
            break;
        case 'x':
        case 'X':
            if(row == ROW_PLAYER){
                removePlayer(menu);
            }
            break;
        case 'q':
        case 'Q':
        case KEY_EOF:
            return MENU_QUIT;
        default:
            if((row == ROW_SEED) && (key >= '0') && (key <= '9')){
                typeSeedDigit(menu, (unsigned int)(key - '0'));
            }
            break;
    }

    return MENU_STAY;
}
