#ifndef AI_CATALOG_H
#define AI_CATALOG_H

#include <stddef.h>

/* Describe una IA disponible. Cada una es un ejecutable propio. */
typedef struct {
    const char *label;                  /* Nombre visible. Solo ASCII, para que alinee con printf. */
    const char *binary;                 /* Nombre del ejecutable. */
    const char *description;            /* Cómo juega, en una línea. */
} AiInfo;

/* Cantidad de IAs del catálogo. */
#define AI_COUNT 5

extern const AiInfo AI_CATALOG[AI_COUNT];

/* Busca una IA por el nombre del ejecutable en path. Devuelve NULL si no está en el catálogo. */
const AiInfo *findAiByPath(const char *path);

#endif
