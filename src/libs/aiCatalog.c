#include <aiCatalog.h>
#include <string.h>

const AiInfo AI_CATALOG[AI_COUNT] = {
    {"Random",      "jugador_random",       "Elige cualquier movimiento válido."},
    {"Greedy",      "jugador",              "Elige siempre la celda vecina de mayor valor."},
    {"Lookahead",   "jugador_lookahead",    "Prueba todos los caminos de varios pasos y sigue el mejor."},
    {"A*",          "jugador_astar",        "Busca la zona más valiosa y va hacia ella por el mejor camino."},
    {"Territorial", "jugador_territorial",  "Busca llegar antes que los rivales a la mayor parte del tablero."}
};

const AiInfo *findAiByPath(const char *path){
    const char *slash = strrchr(path, '/');
    const char *name = (slash != NULL) ? slash + 1 : path;

    for(size_t i = 0; i < AI_COUNT; i++){
        if(strcmp(name, AI_CATALOG[i].binary) == 0){
            return &AI_CATALOG[i];
        }
    }

    return NULL;
}
