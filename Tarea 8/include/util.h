#ifndef BIB_UTIL_H
#define BIB_UTIL_H

#include <stddef.h>

/* Utilidades de cadena y memoria compartidas.
 *
 * Todas las funciones que reservan memoria devuelven un bloque del heap
 * cuya propiedad pasa al llamador, o NULL si no hay memoria.
 */

/* Copia profunda de s. Devuelve NULL si s es NULL o si falla malloc. */
char *bib_strdup(const char *s);

/* Copia como maximo n bytes de s (deteniendose en '\0'). */
char *bib_strndup(const char *s, size_t n);

/* Recorta espacios iniciales y finales in situ y devuelve el nuevo inicio.
 * Es seguro llamarla con NULL (devuelve NULL). */
char *bib_trim(char *s);

/* Copia estilo BSD: garantiza terminacion en '\0' y devuelve strlen(src). */
size_t bib_strlcpy(char *dst, const char *src, size_t dstsize);

/* Capacidad inicial de todo arreglo dinamico (spec 5.3). */
#define BIB_CAP_INICIAL 8

/* Garantiza que el arreglo dinamico tenga capacidad para al menos
 * `necesaria` elementos de `tam_elem` bytes.
 *
 * `items` apunta al puntero del arreglo (puede ser NULL con *items NULL) y
 * `cap` a su capacidad. Crece x2 (desde BIB_CAP_INICIAL) comprobando el
 * desbordamiento de size_t. Devuelve OK o ERR_MEMORIA; si falla, deja
 * *items y *cap intactos (realloc a temporal).
 */
int bib_crecer(void **items, size_t *cap, size_t necesaria, size_t tam_elem);

#endif /* BIB_UTIL_H */
