#ifndef BIB_LIBRO_H
#define BIB_LIBRO_H

#include <stddef.h>

#include "modelo.h"

/* Coleccion de libros y reglas del catalogo (RN-04..RN-08).
 *
 * Propiedad de memoria: libros_push() copia en profundidad los textos;
 * libros_remove_at() y libros_free() liberan los textos de cada elemento.
 * Ninguna funcion libera el struct Libro en si.
 */

int libros_init(Libros *c);            /* reserva la capacidad inicial */
int libros_push(Libros *c, const Libro *v);
Libro *libros_at(Libros *c, size_t i); /* NULL si i >= len */
const Libro *libros_at_const(const Libros *c, size_t i);
ptrdiff_t libros_find_id(const Libros *c, int id); /* indice o -1 */
int libros_remove_at(Libros *c, size_t i);         /* libera textos y compacta */
void libros_free(Libros *c);                       /* idempotente */
int libros_next_id(const Libros *c);               /* max(id)+1, minimo 1 */

/* Libera los textos del libro (no el struct). Acepta NULL. */
void libro_free(Libro *l);

/* INV-02 y RN-04/RN-05. No consulta prestamos. */
int libro_validar(const Libro *l, Error *e);

/* Crea un libro con cantidad_disponible = total. id ya validado por el
 * llamador (RN-01/RN-02): debe ser > 0 y no existir. */
int libro_crear(Libros *c, const char *titulo, const char *autor,
                int total, int id, Error *e);

/* Actualiza titulo, autor y cantidad_total conservando el id.
 *
 * Deriva cantidad_disponible = total - prestados_activos del registro
 * actual (RN-07) y exige total >= prestados_activos (RN-06). No usa el
 * campo cantidad_disponible de `nuevo`. */
int libro_editar(Libros *c, ptrdiff_t idx, const Libro *nuevo, Error *e);

/* Elimina el libro salvo que aparezca en cualquier prestamo (RN-08). */
int libro_eliminar(Libros *c, const Prestamos *p, ptrdiff_t idx, Error *e);

/* Numero de prestamos ACTIVO del libro. Devuelve 0 si p es NULL. */
int libro_prestados_activos(const Prestamos *p, int libro_id);

#endif /* BIB_LIBRO_H */
