#include "validacion.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"

int texto_no_vacio(const char *s)
{
    size_t i;

    if (s == NULL) {
        return 0;
    }

    for (i = 0; s[i] != '\0'; i++) {
        if (!isspace((unsigned char)s[i])) {
            return 1;
        }
    }
    return 0;
}

int validacion_texto(const char *s, const char *campo, size_t max, Error *e)
{
    size_t largo;

    if (!texto_no_vacio(s)) {
        error_set(e, ERR_VALIDACION, "el campo '%s' no puede estar vacio",
                  (campo != NULL) ? campo : "texto");
        return ERR_VALIDACION;
    }

    largo = strlen(s);
    if (largo > max) {
        error_set(e, ERR_VALIDACION,
                  "el campo '%s' supera el maximo de %lu bytes",
                  (campo != NULL) ? campo : "texto", (unsigned long)max);
        return ERR_VALIDACION;
    }

    return OK;
}

static int parsear_entero(const char *s, int *out)
{
    long long valor = 0;
    size_t i;

    if (s == NULL || out == NULL || s[0] == '\0') {
        return 0;
    }

    for (i = 0; s[i] != '\0'; i++) {
        int digito;

        if (!isdigit((unsigned char)s[i])) {
            return 0;
        }
        digito = s[i] - '0';
        if (valor > (INT_MAX - digito) / 10) {
            return 0;
        }
        valor = valor * 10 + digito;
    }

    *out = (int)valor;
    return 1;
}

int entero_positivo(const char *s, int *out)
{
    int valor;

    if (!parsear_entero(s, &valor)) {
        return 0;
    }
    if (valor <= 0) {
        return 0;
    }

    *out = valor;
    return 1;
}

int entero_rango(const char *s, int min, int max, int *out)
{
    int valor;

    if (!parsear_entero(s, &valor)) {
        return 0;
    }
    if (valor < min || valor > max) {
        return 0;
    }

    *out = valor;
    return 1;
}

/* --- Unicidad de identificadores ---------------------------------------- */

static int comparar_ints(const void *a, const void *b)
{
    int va = *(const int *)a;
    int vb = *(const int *)b;

    if (va < vb) {
        return -1;
    }
    if (va > vb) {
        return 1;
    }
    return 0;
}

/* 1 si ids[0..n) son todos > 0 y distintos. */
static int ids_unicos_array(const int *ids, size_t n)
{
    int *copia;
    size_t i;
    int resultado = 1;

    if (n < 2) {
        return (n == 0) ? 1 : (ids[0] > 0);
    }

    copia = (int *)malloc(n * sizeof *copia);
    if (copia == NULL) {
        return 0; /* sin memoria: no se puede certificar la unicidad */
    }
    memcpy(copia, ids, n * sizeof *copia);

    qsort(copia, n, sizeof *copia, comparar_ints);

    if (copia[0] <= 0) {
        resultado = 0;
    }
    for (i = 1; resultado && i < n; i++) {
        if (copia[i] == copia[i - 1] || copia[i] <= 0) {
            resultado = 0;
        }
    }

    free(copia);
    return resultado;
}

#define DEFINE_IDS_UNICOS(NOMBRE, TIPO_COLECCION, CAMPO)                      \
    int NOMBRE(const TIPO_COLECCION *c)                                       \
    {                                                                         \
        int *ids;                                                             \
        size_t i;                                                             \
        int resultado;                                                        \
                                                                              \
        if (c == NULL) {                                                      \
            return 0;                                                         \
        }                                                                     \
        if (c->len == 0) {                                                    \
            return 1;                                                         \
        }                                                                     \
                                                                              \
        ids = (int *)malloc(c->len * sizeof *ids);                            \
        if (ids == NULL) {                                                    \
            return 0;                                                         \
        }                                                                     \
        for (i = 0; i < c->len; i++) {                                        \
            ids[i] = c->items[i].CAMPO;                                       \
        }                                                                     \
        resultado = ids_unicos_array(ids, c->len);                            \
        free(ids);                                                            \
        return resultado;                                                     \
    }

DEFINE_IDS_UNICOS(ids_unicos_libros, Libros, id)
DEFINE_IDS_UNICOS(ids_unicos_estudiantes, Estudiantes, id)
DEFINE_IDS_UNICOS(ids_unicos_empleados, Empleados, id)
DEFINE_IDS_UNICOS(ids_unicos_prestamos, Prestamos, id)

#undef DEFINE_IDS_UNICOS
