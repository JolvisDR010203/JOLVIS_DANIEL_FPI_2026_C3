#include "util.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"

char *bib_strdup(const char *s)
{
    size_t n;
    char *copia;

    if (s == NULL) {
        return NULL;
    }

    n = strlen(s) + 1;
    copia = (char *)malloc(n);
    if (copia == NULL) {
        return NULL;
    }

    memcpy(copia, s, n);
    return copia;
}

char *bib_strndup(const char *s, size_t n)
{
    size_t largo = 0;
    char *copia;

    if (s == NULL) {
        return NULL;
    }

    while (largo < n && s[largo] != '\0') {
        largo++;
    }

    copia = (char *)malloc(largo + 1);
    if (copia == NULL) {
        return NULL;
    }

    memcpy(copia, s, largo);
    copia[largo] = '\0';
    return copia;
}

char *bib_trim(char *s)
{
    size_t inicio = 0;
    size_t largo;

    if (s == NULL) {
        return NULL;
    }

    while (s[inicio] != '\0' && isspace((unsigned char)s[inicio])) {
        inicio++;
    }

    if (inicio > 0) {
        memmove(s, s + inicio, strlen(s + inicio) + 1);
    }

    largo = strlen(s);
    while (largo > 0 && isspace((unsigned char)s[largo - 1])) {
        s[--largo] = '\0';
    }

    return s;
}

size_t bib_strlcpy(char *dst, const char *src, size_t dstsize)
{
    size_t n = 0;
    size_t copia;

    if (src == NULL) {
        src = "";
    }
    n = strlen(src);

    if (dst == NULL || dstsize == 0) {
        return n;
    }

    copia = (n < dstsize - 1) ? n : (dstsize - 1);
    memcpy(dst, src, copia);
    dst[copia] = '\0';
    return n;
}

int bib_crecer(void **items, size_t *cap, size_t necesaria, size_t tam_elem)
{
    size_t nueva;
    void *tmp;

    if (items == NULL || cap == NULL || tam_elem == 0) {
        return ERR_VALIDACION;
    }
    if (necesaria <= *cap) {
        return OK;
    }

    nueva = (*cap > 0) ? *cap : BIB_CAP_INICIAL;
    while (nueva < necesaria) {
        if (nueva > SIZE_MAX / 2) {
            nueva = necesaria;
            break;
        }
        nueva *= 2;
    }

    if (nueva > SIZE_MAX / tam_elem) {
        return ERR_MEMORIA;
    }

    tmp = realloc(*items, nueva * tam_elem);
    if (tmp == NULL) {
        return ERR_MEMORIA;
    }

    *items = tmp;
    *cap = nueva;
    return OK;
}
