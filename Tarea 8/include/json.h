#ifndef BIB_JSON_H
#define BIB_JSON_H

#include <stddef.h>

#include "error.h"

/* DOM JSON minimo y writer en UTF-8.
 *
 * Subconjunto soportado: null, booleanos, enteros (long long), cadenas,
 * arreglos y objetos. Los numeros con fraccion o exponente se rechazan
 * porque el esquema de la biblioteca solo usa enteros.
 *
 * El parser informa la posicion 1-based (linea/columna) del primer error
 * sintactico. La columna se cuenta en bytes, no en caracteres.
 */

#define JSON_MAX_PROFUNDIDAD 32
#define JSON_MAX_BYTES       ((size_t)64 * 1024 * 1024)

typedef enum {
    JSON_NULL = 0,
    JSON_BOOL,
    JSON_NUM,
    JSON_STR,
    JSON_ARRAY,
    JSON_OBJECT
} JsonTipo;

typedef struct JsonVal JsonVal;

typedef struct {
    char    *clave;
    JsonVal *valor;
} JsonPar;

struct JsonVal {
    JsonTipo tipo;
    union {
        int       booleano;
        long long numero;
        char     *cadena;
        struct {
            JsonVal **items;
            size_t    len;
            size_t    cap;
        } arreglo;
        struct {
            JsonPar *pares;
            size_t   len;
            size_t   cap;
        } objeto;
    } u;
};

/* Buffer de texto creciente, siempre terminado en '\0'. */
typedef struct {
    char  *datos;
    size_t len;
    size_t cap;
} Buf;

void  buf_init(Buf *b);
void  buf_free(Buf *b);
int   buf_agregar(Buf *b, const char *s, size_t n);
int   buf_agregar_cstr(Buf *b, const char *s);
#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
int   buf_agregar_fmt(Buf *b, const char *fmt, ...);
const char *buf_datos(const Buf *b);

/* Constructores: devuelven un nodo heap o NULL si no hay memoria. */
JsonVal *json_nuevo_null(void);
JsonVal *json_nuevo_bool(int valor);
JsonVal *json_nuevo_num(long long valor);
JsonVal *json_nuevo_str(const char *cadena); /* copia la cadena */
JsonVal *json_nuevo_objeto(void);
JsonVal *json_nuevo_arreglo(void);

/* Libera el nodo y todo su subarbol. Acepta NULL. */
void json_free(JsonVal *v);

/* Agregado a objetos/arreglos. Devuelven OK, ERR_VALIDACION o
 * ERR_MEMORIA. En caso de exito el nodo pasa a ser propiedad del
 * contenedor; en caso de error el llamador conserva la propiedad. */
int json_obj_agregar(JsonVal *objeto, const char *clave, JsonVal *valor);
int json_arr_agregar(JsonVal *arreglo, JsonVal *valor);

/* Consulta de solo lectura. Devuelven NULL si el tipo o el indice no
 * corresponden. */
const JsonVal *json_obj_get(const JsonVal *objeto, const char *clave);
const JsonVal *json_arr_at(const JsonVal *arreglo, size_t indice);
size_t json_arr_len(const JsonVal *arreglo);

/* Parseo. En exito deja *raiz con el nodo y devuelve OK.
 * ERR_JSON con linea/columna si el documento es invalido,
 * ERR_IO si supera el limite, ERR_MEMORIA o ERR_VALIDACION. */
int json_parse(const char *texto, JsonVal **raiz, Error *e);

/* Igual que json_parse con un limite de bytes explicito (pruebas). */
int json_parse_con_limite(const char *texto, size_t limite,
                          JsonVal **raiz, Error *e);

/* Escapa el contenido de una cadena (sin comillas) segun JSON:
 * comillas, barra invertida, \n \r \t \b \f y controles como \u00XX.
 * Valida UTF-8 y devuelve ERR_VALIDACION si es invalido. */
int json_escape(const char *entrada, Buf *salida);

/* Serializa el arbol completo. Si indentar != 0 usa 2 espacios por nivel
 * y saltos de linea; en caso contrario produce JSON compacto. */
int json_serializar(const JsonVal *raiz, Buf *salida, int indentar);

#endif /* BIB_JSON_H */
