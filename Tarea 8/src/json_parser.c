/* Parser JSON: descenso recursivo con posicion de error, limite de
 * profundidad y limite de tamano. Forma parte del modulo json.c (F2).
 */

#include "json.h"

#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "json_interno.h"
#include "util.h"

/* ==========================================================================
 * Parser
 * ========================================================================== */

typedef struct {
    const char *src;
    size_t      len;
    size_t      pos;
    int         linea;
    int         columna;
    Error      *err;
} Parser;

static char p_actual(const Parser *p)
{
    return (p->pos < p->len) ? p->src[p->pos] : '\0';
}

static int p_fin(const Parser *p)
{
    return p->pos >= p->len;
}

static void p_avanzar(Parser *p)
{
    if (p->pos >= p->len) {
        return;
    }
    if (p->src[p->pos] == '\n') {
        p->linea++;
        p->columna = 1;
    } else {
        p->columna++;
    }
    p->pos++;
}

static void p_error(Parser *p, const char *fmt, ...)
{
    char mensaje[BIB_ERROR_MSG_MAX];
    va_list ap;

    if (p == NULL || p->err == NULL) {
        return;
    }

    va_start(ap, fmt);
    vsnprintf(mensaje, sizeof mensaje, fmt, ap);
    va_end(ap);

    error_set(p->err, ERR_JSON, "%s", mensaje);
    error_set_posicion(p->err, p->linea, p->columna);
}

static void p_error_memoria(Parser *p)
{
    if (p == NULL || p->err == NULL) {
        return;
    }
    error_set(p->err, ERR_MEMORIA, "sin memoria durante el parseo");
    error_set_posicion(p->err, p->linea, p->columna);
}

static void p_saltar_espacios(Parser *p)
{
    for (;;) {
        char c = p_actual(p);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            p_avanzar(p);
        } else {
            break;
        }
    }
}

static JsonVal *parse_valor(Parser *p, int profundidad);

static int leer_hex4(Parser *p, unsigned long *salida)
{
    unsigned long valor = 0;
    int i;

    for (i = 0; i < 4; i++) {
        char c = p_actual(p);
        int digito;

        if (c >= '0' && c <= '9') {
            digito = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            digito = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            digito = c - 'A' + 10;
        } else {
            p_error(p, "se esperaban 4 digitos hexadecimales");
            return 0;
        }
        valor = valor * 16 + (unsigned long)digito;
        p_avanzar(p);
    }

    *salida = valor;
    return 1;
}

/* Lee una cadena JSON (la comilla inicial ya es el caracter actual) y
 * devuelve su contenido en UTF-8, o NULL con error fijado. */
static char *parse_cadena(Parser *p)
{
    Buf b;

    buf_init(&b);
    p_avanzar(p); /* comilla inicial */

    for (;;) {
        unsigned char c;

        if (p_fin(p)) {
            p_error(p, "cadena sin cerrar");
            buf_free(&b);
            return NULL;
        }

        c = (unsigned char)p_actual(p);

        if (c == '"') {
            p_avanzar(p);
            break;
        }

        if (c < 0x20) {
            p_error(p, "caracter de control sin escapar en la cadena");
            buf_free(&b);
            return NULL;
        }

        if (c == '\\') {
            char escape;

            p_avanzar(p);
            if (p_fin(p)) {
                p_error(p, "secuencia de escape incompleta");
                buf_free(&b);
                return NULL;
            }

            escape = p_actual(p);
            p_avanzar(p);

            if (escape == '"') {
                if (buf_agregar(&b, "\"", 1) != OK) goto memoria;
            } else if (escape == '\\') {
                if (buf_agregar(&b, "\\", 1) != OK) goto memoria;
            } else if (escape == '/') {
                if (buf_agregar(&b, "/", 1) != OK) goto memoria;
            } else if (escape == 'b') {
                if (buf_agregar(&b, "\b", 1) != OK) goto memoria;
            } else if (escape == 'f') {
                if (buf_agregar(&b, "\f", 1) != OK) goto memoria;
            } else if (escape == 'n') {
                if (buf_agregar(&b, "\n", 1) != OK) goto memoria;
            } else if (escape == 'r') {
                if (buf_agregar(&b, "\r", 1) != OK) goto memoria;
            } else if (escape == 't') {
                if (buf_agregar(&b, "\t", 1) != OK) goto memoria;
            } else if (escape == 'u') {
                unsigned long cp;

                if (!leer_hex4(p, &cp)) {
                    buf_free(&b);
                    return NULL;
                }

                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    unsigned long bajo;

                    if (p_actual(p) != '\\' || p->pos + 1 >= p->len ||
                        p->src[p->pos + 1] != 'u') {
                        p_error(p, "se esperaba el segundo par sustituto");
                        buf_free(&b);
                        return NULL;
                    }
                    p_avanzar(p); /* '\\' */
                    p_avanzar(p); /* 'u' */
                    if (!leer_hex4(p, &bajo)) {
                        buf_free(&b);
                        return NULL;
                    }
                    if (bajo < 0xDC00 || bajo > 0xDFFF) {
                        p_error(p, "par sustituto invalido");
                        buf_free(&b);
                        return NULL;
                    }
                    cp = 0x10000UL + ((cp - 0xD800UL) << 10) +
                         (bajo - 0xDC00UL);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    p_error(p, "medio par sustituto sin precedente");
                    buf_free(&b);
                    return NULL;
                }

                if (cp == 0) {
                    p_error(p, "no se admite el caracter NUL en cadenas");
                    buf_free(&b);
                    return NULL;
                }

                if (json_utf8_agregar(&b, cp) != OK) {
                    p_error(p, "code point invalido");
                    buf_free(&b);
                    return NULL;
                }
            } else {
                p_error(p, "secuencia de escape invalida '\\%c'", escape);
                buf_free(&b);
                return NULL;
            }
            continue;
        }

        if (c < 0x80) {
            char ch = (char)c;
            if (buf_agregar(&b, &ch, 1) != OK) goto memoria;
            p_avanzar(p);
        } else {
            size_t n = json_utf8_longitud((const unsigned char *)p->src + p->pos,
                                     p->len - p->pos);
            size_t i;

            if (n == 0) {
                p_error(p, "secuencia UTF-8 invalida en la cadena");
                buf_free(&b);
                return NULL;
            }
            if (buf_agregar(&b, p->src + p->pos, n) != OK) goto memoria;
            for (i = 0; i < n; i++) {
                p_avanzar(p);
            }
        }
    }

    if (b.datos == NULL) {
        char *vacia = bib_strdup("");
        if (vacia == NULL) {
            p_error_memoria(p);
            return NULL;
        }
        return vacia;
    }
    return b.datos; /* transferencia de propiedad */

memoria:
    p_error_memoria(p);
    buf_free(&b);
    return NULL;
}

static int parse_literal(Parser *p, const char *literal)
{
    size_t i;

    for (i = 0; literal[i] != '\0'; i++) {
        if (p_fin(p) || p_actual(p) != literal[i]) {
            p_error(p, "literal '%s' invalido", literal);
            return 0;
        }
        p_avanzar(p);
    }
    return 1;
}

static int parse_numero(Parser *p, long long *salida)
{
    int negativo = 0;
    long long valor = 0;

    if (p_actual(p) == '-') {
        negativo = 1;
        p_avanzar(p);
    }

    if (!isdigit((unsigned char)p_actual(p))) {
        p_error(p, "se esperaba un digito");
        return 0;
    }

    if (p_actual(p) == '0') {
        p_avanzar(p);
        if (isdigit((unsigned char)p_actual(p))) {
            p_error(p, "no se admiten ceros iniciales");
            return 0;
        }
    } else {
        while (isdigit((unsigned char)p_actual(p))) {
            int digito = p_actual(p) - '0';

            if (valor > (LLONG_MAX - digito) / 10) {
                p_error(p, "numero entero fuera de rango");
                return 0;
            }
            valor = valor * 10 + digito;
            p_avanzar(p);
        }
    }

    if (p_actual(p) == '.' || p_actual(p) == 'e' || p_actual(p) == 'E') {
        p_error(p, "solo se admiten numeros enteros");
        return 0;
    }

    *salida = negativo ? -valor : valor;
    return 1;
}

static JsonVal *parse_objeto(Parser *p, int profundidad)
{
    JsonVal *objeto = json_nuevo_tipo(JSON_OBJECT);

    if (objeto == NULL) {
        p_error_memoria(p);
        return NULL;
    }

    p_avanzar(p); /* '{' */
    p_saltar_espacios(p);

    if (p_actual(p) == '}') {
        p_avanzar(p);
        return objeto;
    }

    for (;;) {
        char *clave;
        JsonVal *valor;

        p_saltar_espacios(p);
        if (p_actual(p) != '"') {
            p_error(p, "se esperaba una clave de objeto entre comillas");
            json_free(objeto);
            return NULL;
        }

        clave = parse_cadena(p);
        if (clave == NULL) {
            json_free(objeto);
            return NULL;
        }

        p_saltar_espacios(p);
        if (p_actual(p) != ':') {
            free(clave);
            p_error(p, "se esperaba ':'");
            json_free(objeto);
            return NULL;
        }
        p_avanzar(p);

        valor = parse_valor(p, profundidad + 1);
        if (valor == NULL) {
            free(clave);
            json_free(objeto);
            return NULL;
        }

        if (json_obj_agregar(objeto, clave, valor) != OK) {
            free(clave);
            json_free(valor);
            json_free(objeto);
            p_error_memoria(p);
            return NULL;
        }
        free(clave);

        p_saltar_espacios(p);
        if (p_actual(p) == ',') {
            p_avanzar(p);
            continue;
        }
        if (p_actual(p) == '}') {
            p_avanzar(p);
            return objeto;
        }

        p_error(p, "se esperaba ',' o '}'");
        json_free(objeto);
        return NULL;
    }
}

static JsonVal *parse_arreglo(Parser *p, int profundidad)
{
    JsonVal *arreglo = json_nuevo_tipo(JSON_ARRAY);

    if (arreglo == NULL) {
        p_error_memoria(p);
        return NULL;
    }

    p_avanzar(p); /* '[' */
    p_saltar_espacios(p);

    if (p_actual(p) == ']') {
        p_avanzar(p);
        return arreglo;
    }

    for (;;) {
        JsonVal *valor = parse_valor(p, profundidad + 1);

        if (valor == NULL) {
            json_free(arreglo);
            return NULL;
        }
        if (json_arr_agregar(arreglo, valor) != OK) {
            json_free(valor);
            json_free(arreglo);
            p_error_memoria(p);
            return NULL;
        }

        p_saltar_espacios(p);
        if (p_actual(p) == ',') {
            p_avanzar(p);
            continue;
        }
        if (p_actual(p) == ']') {
            p_avanzar(p);
            return arreglo;
        }

        p_error(p, "se esperaba ',' o ']'");
        json_free(arreglo);
        return NULL;
    }
}

static JsonVal *parse_valor(Parser *p, int profundidad)
{
    char c;
    JsonVal *v;

    if (profundidad > JSON_MAX_PROFUNDIDAD) {
        p_error(p, "profundidad maxima (%d) excedida", JSON_MAX_PROFUNDIDAD);
        return NULL;
    }

    p_saltar_espacios(p);

    if (p_fin(p)) {
        p_error(p, "se esperaba un valor");
        return NULL;
    }

    c = p_actual(p);

    if (c == '{') {
        return parse_objeto(p, profundidad);
    }
    if (c == '[') {
        return parse_arreglo(p, profundidad);
    }
    if (c == '"') {
        char *cadena = parse_cadena(p);
        if (cadena == NULL) {
            return NULL;
        }
        v = json_nuevo_tipo(JSON_STR);
        if (v == NULL) {
            free(cadena);
            p_error_memoria(p);
            return NULL;
        }
        v->u.cadena = cadena;
        return v;
    }
    if (c == 't') {
        if (!parse_literal(p, "true")) {
            return NULL;
        }
        v = json_nuevo_bool(1);
        if (v == NULL) {
            p_error_memoria(p);
        }
        return v;
    }
    if (c == 'f') {
        if (!parse_literal(p, "false")) {
            return NULL;
        }
        v = json_nuevo_bool(0);
        if (v == NULL) {
            p_error_memoria(p);
        }
        return v;
    }
    if (c == 'n') {
        if (!parse_literal(p, "null")) {
            return NULL;
        }
        v = json_nuevo_null();
        if (v == NULL) {
            p_error_memoria(p);
        }
        return v;
    }
    if (c == '-' || isdigit((unsigned char)c)) {
        long long numero;

        if (!parse_numero(p, &numero)) {
            return NULL;
        }
        v = json_nuevo_num(numero);
        if (v == NULL) {
            p_error_memoria(p);
        }
        return v;
    }

    p_error(p, "caracter inesperado '%c'", (c >= 0x20 && c < 0x7F) ? c : '?');
    return NULL;
}

int json_parse_con_limite(const char *texto, size_t limite,
                          JsonVal **raiz, Error *e)
{
    Parser p;
    JsonVal *valor;
    size_t n;

    if (raiz != NULL) {
        *raiz = NULL;
    }
    if (e != NULL) {
        error_limpiar(e);
    }

    if (texto == NULL || raiz == NULL) {
        error_set(e, ERR_VALIDACION, "argumentos invalidos para json_parse");
        return ERR_VALIDACION;
    }

    n = strlen(texto);
    if (n > limite) {
        error_set(e, ERR_IO,
                  "el documento (%lu bytes) excede el limite de %lu bytes",
                  (unsigned long)n, (unsigned long)limite);
        return ERR_IO;
    }
    if (n == 0) {
        error_set(e, ERR_JSON, "documento JSON vacio");
        error_set_posicion(e, 1, 1);
        return ERR_JSON;
    }

    p.src = texto;
    p.len = n;
    p.pos = 0;
    p.linea = 1;
    p.columna = 1;
    p.err = e;

    valor = parse_valor(&p, 1);
    if (valor == NULL) {
        if (e != NULL && e->codigo != OK) {
            return (int)e->codigo;
        }
        return ERR_JSON;
    }

    p_saltar_espacios(&p);
    if (!p_fin(&p)) {
        p_error(&p, "contenido extra despues del valor raiz");
        json_free(valor);
        return ERR_JSON;
    }

    *raiz = valor;
    return OK;
}

int json_parse(const char *texto, JsonVal **raiz, Error *e)
{
    return json_parse_con_limite(texto, JSON_MAX_BYTES, raiz, e);
}
