/* Escritura JSON: escapado de cadenas y serializacion del DOM.
 * Forma parte del modulo json.c (F2).
 */

#include "json.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "json_interno.h"

/* ==========================================================================
 * Escritura
 * ========================================================================== */

int json_escape(const char *entrada, Buf *salida)
{
    size_t i;
    size_t len;

    if (entrada == NULL || salida == NULL) {
        return ERR_VALIDACION;
    }

    len = strlen(entrada);
    i = 0;

    while (i < len) {
        unsigned char c = (unsigned char)entrada[i];

        switch (c) {
        case '"':
            if (buf_agregar(salida, "\\\"", 2) != OK) return ERR_MEMORIA;
            i++;
            break;
        case '\\':
            if (buf_agregar(salida, "\\\\", 2) != OK) return ERR_MEMORIA;
            i++;
            break;
        case '\n':
            if (buf_agregar(salida, "\\n", 2) != OK) return ERR_MEMORIA;
            i++;
            break;
        case '\r':
            if (buf_agregar(salida, "\\r", 2) != OK) return ERR_MEMORIA;
            i++;
            break;
        case '\t':
            if (buf_agregar(salida, "\\t", 2) != OK) return ERR_MEMORIA;
            i++;
            break;
        case '\b':
            if (buf_agregar(salida, "\\b", 2) != OK) return ERR_MEMORIA;
            i++;
            break;
        case '\f':
            if (buf_agregar(salida, "\\f", 2) != OK) return ERR_MEMORIA;
            i++;
            break;
        default:
            if (c < 0x20) {
                char esc[8];
                int n = snprintf(esc, sizeof esc, "\\u%04X", (unsigned)c);
                if (n < 0) {
                    return ERR_VALIDACION;
                }
                if (buf_agregar(salida, esc, (size_t)n) != OK) {
                    return ERR_MEMORIA;
                }
                i++;
            } else if (c < 0x80) {
                if (buf_agregar(salida, (const char *)&entrada[i], 1) != OK) {
                    return ERR_MEMORIA;
                }
                i++;
            } else {
                size_t n = json_utf8_longitud((const unsigned char *)entrada + i,
                                         len - i);
                if (n == 0) {
                    return ERR_VALIDACION;
                }
                if (buf_agregar(salida, entrada + i, n) != OK) {
                    return ERR_MEMORIA;
                }
                i += n;
            }
            break;
        }
    }

    return OK;
}

static int indentar_nivel(Buf *b, int nivel)
{
    int i;

    for (i = 0; i < nivel; i++) {
        if (buf_agregar(b, "  ", 2) != OK) {
            return ERR_MEMORIA;
        }
    }
    return OK;
}

#define CAT(b, s) \
    do { \
        if (buf_agregar_cstr((b), (s)) != OK) { \
            return ERR_MEMORIA; \
        } \
    } while (0)

static int serializar(const JsonVal *v, Buf *b, int indentar, int nivel)
{
    size_t i;

    if (v == NULL) {
        return ERR_VALIDACION;
    }

    switch (v->tipo) {
    case JSON_NULL:
        return buf_agregar_cstr(b, "null");

    case JSON_BOOL:
        return buf_agregar_cstr(b, v->u.booleano ? "true" : "false");

    case JSON_NUM:
        return buf_agregar_fmt(b, "%lld", v->u.numero);

    case JSON_STR:
        if (buf_agregar_cstr(b, "\"") != OK) {
            return ERR_MEMORIA;
        }
        {
            int r = json_escape(v->u.cadena, b);
            if (r != OK) {
                return r;
            }
        }
        if (buf_agregar_cstr(b, "\"") != OK) {
            return ERR_MEMORIA;
        }
        return OK;

    case JSON_ARRAY:
        if (v->u.arreglo.len == 0) {
            return buf_agregar_cstr(b, "[]");
        }
        CAT(b, "[");
        if (indentar) {
            CAT(b, "\n");
        }
        for (i = 0; i < v->u.arreglo.len; i++) {
            if (indentar) {
                if (indentar_nivel(b, nivel + 1) != OK) {
                    return ERR_MEMORIA;
                }
            }
            if (serializar(v->u.arreglo.items[i], b, indentar, nivel + 1) != OK) {
                return ERR_MEMORIA;
            }
            if (i + 1 < v->u.arreglo.len) {
                CAT(b, ",");
            }
            if (indentar) {
                CAT(b, "\n");
            }
        }
        if (indentar) {
            if (indentar_nivel(b, nivel) != OK) {
                return ERR_MEMORIA;
            }
        }
        CAT(b, "]");
        return OK;

    case JSON_OBJECT:
        if (v->u.objeto.len == 0) {
            return buf_agregar_cstr(b, "{}");
        }
        CAT(b, "{");
        if (indentar) {
            CAT(b, "\n");
        }
        for (i = 0; i < v->u.objeto.len; i++) {
            if (indentar) {
                if (indentar_nivel(b, nivel + 1) != OK) {
                    return ERR_MEMORIA;
                }
            }
            CAT(b, "\"");
            {
                int r = json_escape(v->u.objeto.pares[i].clave, b);
                if (r != OK) {
                    return r;
                }
            }
            CAT(b, "\":");
            if (indentar) {
                CAT(b, " ");
            }
            if (serializar(v->u.objeto.pares[i].valor, b, indentar,
                           nivel + 1) != OK) {
                return ERR_MEMORIA;
            }
            if (i + 1 < v->u.objeto.len) {
                CAT(b, ",");
            }
            if (indentar) {
                CAT(b, "\n");
            }
        }
        if (indentar) {
            if (indentar_nivel(b, nivel) != OK) {
                return ERR_MEMORIA;
            }
        }
        CAT(b, "}");
        return OK;
    }

    return ERR_VALIDACION;
}

#undef CAT

int json_serializar(const JsonVal *raiz, Buf *salida, int indentar)
{
    if (raiz == NULL || salida == NULL) {
        return ERR_VALIDACION;
    }
    return serializar(raiz, salida, indentar, 0);
}

