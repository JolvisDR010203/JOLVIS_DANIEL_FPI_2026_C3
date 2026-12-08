#include "json.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "json_interno.h"
#include "util.h"

/* ==========================================================================
 * Buffer de texto
 * ========================================================================== */

void buf_init(Buf *b)
{
    if (b == NULL) {
        return;
    }
    b->datos = NULL;
    b->len = 0;
    b->cap = 0;
}

void buf_free(Buf *b)
{
    if (b == NULL) {
        return;
    }
    free(b->datos);
    b->datos = NULL;
    b->len = 0;
    b->cap = 0;
}

static int buf_reservar(Buf *b, size_t extra)
{
    size_t necesario;
    size_t nueva_cap;
    char *nuevo;

    if (b == NULL) {
        return ERR_MEMORIA;
    }
    if (extra > SIZE_MAX - b->len - 1) {
        return ERR_MEMORIA;
    }

    necesario = b->len + extra + 1; /* incluye '\0' */
    if (necesario <= b->cap) {
        return OK;
    }

    nueva_cap = (b->cap > 0) ? b->cap : 64;
    while (nueva_cap < necesario) {
        if (nueva_cap > SIZE_MAX / 2) {
            nueva_cap = necesario;
            break;
        }
        nueva_cap *= 2;
    }

    nuevo = (char *)realloc(b->datos, nueva_cap);
    if (nuevo == NULL) {
        return ERR_MEMORIA;
    }

    b->datos = nuevo;
    b->cap = nueva_cap;
    return OK;
}

int buf_agregar(Buf *b, const char *s, size_t n)
{
    if (buf_reservar(b, n) != OK) {
        return ERR_MEMORIA;
    }
    if (n > 0 && s != NULL) {
        memcpy(b->datos + b->len, s, n);
    }
    b->len += n;
    b->datos[b->len] = '\0';
    return OK;
}

int buf_agregar_cstr(Buf *b, const char *s)
{
    if (s == NULL) {
        return ERR_VALIDACION;
    }
    return buf_agregar(b, s, strlen(s));
}

int buf_agregar_fmt(Buf *b, const char *fmt, ...)
{
    char local[96];
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsnprintf(local, sizeof local, fmt, ap);
    va_end(ap);

    if (n < 0) {
        return ERR_VALIDACION;
    }
    if ((size_t)n < sizeof local) {
        return buf_agregar(b, local, (size_t)n);
    }

    {
        char *grande = (char *)malloc((size_t)n + 1);
        int r;

        if (grande == NULL) {
            return ERR_MEMORIA;
        }
        va_start(ap, fmt);
        vsnprintf(grande, (size_t)n + 1, fmt, ap);
        va_end(ap);
        r = buf_agregar(b, grande, (size_t)n);
        free(grande);
        return r;
    }
}

const char *buf_datos(const Buf *b)
{
    if (b == NULL || b->datos == NULL) {
        return "";
    }
    return b->datos;
}

/* ==========================================================================
 * Nodos
 * ========================================================================== */

JsonVal *json_nuevo_tipo(JsonTipo tipo)
{
    JsonVal *v = (JsonVal *)calloc(1, sizeof *v);

    if (v != NULL) {
        v->tipo = tipo;
    }
    return v;
}

JsonVal *json_nuevo_null(void)
{
    return json_nuevo_tipo(JSON_NULL);
}

JsonVal *json_nuevo_bool(int valor)
{
    JsonVal *v = json_nuevo_tipo(JSON_BOOL);

    if (v != NULL) {
        v->u.booleano = (valor != 0) ? 1 : 0;
    }
    return v;
}

JsonVal *json_nuevo_num(long long valor)
{
    JsonVal *v = json_nuevo_tipo(JSON_NUM);

    if (v != NULL) {
        v->u.numero = valor;
    }
    return v;
}

JsonVal *json_nuevo_str(const char *cadena)
{
    JsonVal *v;
    char *copia;

    if (cadena == NULL) {
        return NULL;
    }
    copia = bib_strdup(cadena);
    if (copia == NULL) {
        return NULL;
    }

    v = json_nuevo_tipo(JSON_STR);
    if (v == NULL) {
        free(copia);
        return NULL;
    }
    v->u.cadena = copia;
    return v;
}

JsonVal *json_nuevo_objeto(void)
{
    return json_nuevo_tipo(JSON_OBJECT);
}

JsonVal *json_nuevo_arreglo(void)
{
    return json_nuevo_tipo(JSON_ARRAY);
}

void json_free(JsonVal *v)
{
    size_t i;

    if (v == NULL) {
        return;
    }

    switch (v->tipo) {
    case JSON_STR:
        free(v->u.cadena);
        break;
    case JSON_ARRAY:
        for (i = 0; i < v->u.arreglo.len; i++) {
            json_free(v->u.arreglo.items[i]);
        }
        free(v->u.arreglo.items);
        break;
    case JSON_OBJECT:
        for (i = 0; i < v->u.objeto.len; i++) {
            free(v->u.objeto.pares[i].clave);
            json_free(v->u.objeto.pares[i].valor);
        }
        free(v->u.objeto.pares);
        break;
    default:
        break;
    }

    free(v);
}

static int crecer_arreglo(JsonVal *arreglo)
{
    size_t cap = arreglo->u.arreglo.cap;
    size_t nueva = (cap > 0) ? cap * 2 : 8;
    JsonVal **items;

    if (nueva < cap || nueva > SIZE_MAX / sizeof *items) {
        return ERR_MEMORIA;
    }
    items = (JsonVal **)realloc(arreglo->u.arreglo.items,
                                nueva * sizeof *items);
    if (items == NULL) {
        return ERR_MEMORIA;
    }
    arreglo->u.arreglo.items = items;
    arreglo->u.arreglo.cap = nueva;
    return OK;
}

static int crecer_objeto(JsonVal *objeto)
{
    size_t cap = objeto->u.objeto.cap;
    size_t nueva = (cap > 0) ? cap * 2 : 8;
    JsonPar *pares;

    if (nueva < cap || nueva > SIZE_MAX / sizeof *pares) {
        return ERR_MEMORIA;
    }
    pares = (JsonPar *)realloc(objeto->u.objeto.pares,
                               nueva * sizeof *pares);
    if (pares == NULL) {
        return ERR_MEMORIA;
    }
    objeto->u.objeto.pares = pares;
    objeto->u.objeto.cap = nueva;
    return OK;
}

int json_arr_agregar(JsonVal *arreglo, JsonVal *valor)
{
    if (arreglo == NULL || valor == NULL || arreglo->tipo != JSON_ARRAY) {
        return ERR_VALIDACION;
    }

    if (arreglo->u.arreglo.len == arreglo->u.arreglo.cap) {
        int r = crecer_arreglo(arreglo);
        if (r != OK) {
            return r;
        }
    }

    arreglo->u.arreglo.items[arreglo->u.arreglo.len] = valor;
    arreglo->u.arreglo.len++;
    return OK;
}

int json_obj_agregar(JsonVal *objeto, const char *clave, JsonVal *valor)
{
    char *copia;

    if (objeto == NULL || clave == NULL || valor == NULL ||
        objeto->tipo != JSON_OBJECT) {
        return ERR_VALIDACION;
    }

    if (objeto->u.objeto.len == objeto->u.objeto.cap) {
        int r = crecer_objeto(objeto);
        if (r != OK) {
            return r;
        }
    }

    copia = bib_strdup(clave);
    if (copia == NULL) {
        return ERR_MEMORIA;
    }

    objeto->u.objeto.pares[objeto->u.objeto.len].clave = copia;
    objeto->u.objeto.pares[objeto->u.objeto.len].valor = valor;
    objeto->u.objeto.len++;
    return OK;
}

const JsonVal *json_obj_get(const JsonVal *objeto, const char *clave)
{
    size_t i;

    if (objeto == NULL || clave == NULL || objeto->tipo != JSON_OBJECT) {
        return NULL;
    }

    for (i = 0; i < objeto->u.objeto.len; i++) {
        if (strcmp(objeto->u.objeto.pares[i].clave, clave) == 0) {
            return objeto->u.objeto.pares[i].valor;
        }
    }
    return NULL;
}

const JsonVal *json_arr_at(const JsonVal *arreglo, size_t indice)
{
    if (arreglo == NULL || arreglo->tipo != JSON_ARRAY ||
        indice >= arreglo->u.arreglo.len) {
        return NULL;
    }
    return arreglo->u.arreglo.items[indice];
}

size_t json_arr_len(const JsonVal *arreglo)
{
    if (arreglo == NULL || arreglo->tipo != JSON_ARRAY) {
        return 0;
    }
    return arreglo->u.arreglo.len;
}

/* ==========================================================================
 * UTF-8
 * ========================================================================== */

/* Devuelve la longitud de la secuencia UTF-8 valida en s (maximo n
 * bytes), o 0 si es invalida o esta incompleta. */
size_t json_utf8_longitud(const unsigned char *s, size_t n)
{
    unsigned char c;

    if (n == 0) {
        return 0;
    }
    c = s[0];

    if (c < 0x80) {
        return 1;
    }
    if (c >= 0xC2 && c <= 0xDF) {
        if (n < 2 || (s[1] & 0xC0) != 0x80) {
            return 0;
        }
        return 2;
    }
    if (c >= 0xE0 && c <= 0xEF) {
        if (n < 3) {
            return 0;
        }
        if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) {
            return 0;
        }
        if (c == 0xE0 && s[1] < 0xA0) {
            return 0; /* sobrecodificado */
        }
        if (c == 0xED && s[1] > 0x9F) {
            return 0; /* sustituto UTF-16 */
        }
        return 3;
    }
    if (c >= 0xF0 && c <= 0xF4) {
        if (n < 4) {
            return 0;
        }
        if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 ||
            (s[3] & 0xC0) != 0x80) {
            return 0;
        }
        if (c == 0xF0 && s[1] < 0x90) {
            return 0;
        }
        if (c == 0xF4 && s[1] > 0x8F) {
            return 0;
        }
        return 4;
    }
    return 0;
}

int json_utf8_agregar(Buf *b, unsigned long cp)
{
    char tmp[4];

    if (cp <= 0x7F) {
        tmp[0] = (char)cp;
        return buf_agregar(b, tmp, 1);
    }
    if (cp <= 0x7FF) {
        tmp[0] = (char)(0xC0 | (cp >> 6));
        tmp[1] = (char)(0x80 | (cp & 0x3F));
        return buf_agregar(b, tmp, 2);
    }
    if (cp >= 0xD800 && cp <= 0xDFFF) {
        return ERR_VALIDACION;
    }
    if (cp <= 0xFFFF) {
        tmp[0] = (char)(0xE0 | (cp >> 12));
        tmp[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[2] = (char)(0x80 | (cp & 0x3F));
        return buf_agregar(b, tmp, 3);
    }
    if (cp <= 0x10FFFF) {
        tmp[0] = (char)(0xF0 | (cp >> 18));
        tmp[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        tmp[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        tmp[3] = (char)(0x80 | (cp & 0x3F));
        return buf_agregar(b, tmp, 4);
    }
    return ERR_VALIDACION;
}

