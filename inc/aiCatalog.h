#ifndef AI_CATALOG_H
#define AI_CATALOG_H

#include <stddef.h>

/* Describe un tipo de jugador: una IA o el humano. Cada uno es un ejecutable propio. */
typedef struct {
    const char *label;                  /* Nombre visible. Solo ASCII, para que alinee con printf. */
    const char *binary;                 /* Nombre del ejecutable. */
    const char *description;            /* Cómo juega, en una línea. */
} AiInfo;

/* Las IAs ocupan los primeros AI_COUNT lugares del catálogo y el humano va al final. */
#define AI_COUNT 5
#define HUMAN_INDEX AI_COUNT
#define CATALOG_COUNT (AI_COUNT + 1)

extern const AiInfo AI_CATALOG[CATALOG_COUNT];

/* Busca un tipo de jugador por el nombre del ejecutable en path. NULL si no está en el catálogo. */
const AiInfo *findAiByPath(const char *path);

#endif
