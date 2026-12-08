#ifndef BIB_JSON_INTERNO_H
#define BIB_JSON_INTERNO_H

#include <stddef.h>

#include "json.h"

/* Declaraciones internas del modulo JSON. No forman parte de la API
 * publica definida en json.h. */

/* Crea un nodo vacio del tipo indicado (usado por el parser). */
JsonVal *json_nuevo_tipo(JsonTipo tipo);

/* Longitud de la secuencia UTF-8 valida en s (maximo n bytes), o 0 si es
 * invalida o esta incompleta. */
size_t json_utf8_longitud(const unsigned char *s, size_t n);

/* Agrega el code point cp codificado en UTF-8 al buffer. */
int json_utf8_agregar(Buf *b, unsigned long cp);

#endif /* BIB_JSON_INTERNO_H */
