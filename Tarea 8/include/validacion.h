#ifndef BIB_VALIDACION_H
#define BIB_VALIDACION_H

#include <stddef.h>

#include "modelo.h"

/* Validaciones compartidas por el dominio.
 *
 * No imprimen por pantalla: devuelven 1/0 o un CodigoError y, cuando
 * corresponde, describen el problema en un Error.
 */

/* Longitud maxima de los textos de usuario (RN-04). */
#define BIB_TEXTO_MAX 4096

/* 1 si s no es NULL y contiene al menos un caracter que no sea espacio. */
int texto_no_vacio(const char *s);

/* Valida un campo de texto obligatorio: no NULL, no vacio tras ignorar
 * espacios y de a lo sumo max bytes.
 *
 * Devuelve OK, o ERR_VALIDACION fijando en e (si e != NULL) un mensaje que
 * nombra el campo. No modifica s.
 */
int validacion_texto(const char *s, const char *campo, size_t max, Error *e);

/* Interpreta s como entero decimal sin signo. Devuelve 1 y escribe *out si
 * son solo digitos y el valor encaja en int; 0 en caso contrario.
 * No modifica *out si falla. */
int entero_positivo(const char *s, int *out);

/* Igual que entero_positivo() pero exige min <= valor <= max. */
int entero_rango(const char *s, int min, int max, int *out);

/* INV-01: 1 si todos los id son > 0 y no se repiten; 0 si no.
 * Coste O(n log n) para soportar catalogos grandes (AC-06). */
int ids_unicos_libros(const Libros *c);
int ids_unicos_estudiantes(const Estudiantes *c);
int ids_unicos_empleados(const Empleados *c);
int ids_unicos_prestamos(const Prestamos *c);

#endif /* BIB_VALIDACION_H */
