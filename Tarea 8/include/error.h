#ifndef BIB_ERROR_H
#define BIB_ERROR_H

/* Codigos de error unificados y transporte de mensajes.
 *
 * Contrato general: las funciones de dominio y de infraestructura no
 * imprimen por pantalla; informan el resultado mediante CodigoError y,
 * opcionalmente, describen el problema en un Error.
 */

#define BIB_ERROR_MSG_MAX 256

typedef enum {
    OK = 0,
    ERR_VALIDACION,
    ERR_DUPLICADO,
    ERR_NO_ENCONTRADO,
    ERR_REGLA_NEGOCIO,
    ERR_MEMORIA,
    ERR_IO,
    ERR_JSON
} CodigoError;

typedef struct {
    CodigoError codigo;
    char        mensaje[BIB_ERROR_MSG_MAX];
    int         linea;    /* 1-based; 0 si no aplica (errores JSON) */
    int         columna;  /* 1-based; 0 si no aplica */
} Error;

/* Deja el error en estado OK y sin mensaje. Acepta NULL. */
void error_limpiar(Error *e);

/* Fija codigo y mensaje (formato printf). Limpia linea/columna.
 * e o fmt pueden ser NULL. */
#if defined(__GNUC__)
__attribute__((format(printf, 3, 4)))
#endif
void error_set(Error *e, CodigoError codigo, const char *fmt, ...);

/* Anade la posicion a un error ya fijado con error_set(). */
void error_set_posicion(Error *e, int linea, int columna);

/* Nombre estable del codigo, p. ej. "ERR_VALIDACION". */
const char *error_codigo_nombre(CodigoError codigo);

#endif /* BIB_ERROR_H */
