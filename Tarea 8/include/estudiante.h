#ifndef BIB_ESTUDIANTE_H
#define BIB_ESTUDIANTE_H

#include <stddef.h>

#include "modelo.h"

/* Coleccion de estudiantes y reglas RN-09..RN-12.
 *
 * Mismos contratos de memoria que Libros: copia profunda al insertar y
 * liberacion de textos al eliminar o liberar la coleccion.
 */

int estudiantes_init(Estudiantes *c);
int estudiantes_push(Estudiantes *c, const Estudiante *v);
Estudiante *estudiantes_at(Estudiantes *c, size_t i);
const Estudiante *estudiantes_at_const(const Estudiantes *c, size_t i);
ptrdiff_t estudiantes_find_id(const Estudiantes *c, int id);
int estudiantes_remove_at(Estudiantes *c, size_t i);
void estudiantes_free(Estudiantes *c);
int estudiantes_next_id(const Estudiantes *c);

/* Libera nombre y carrera (no el struct). Acepta NULL. */
void estudiante_free(Estudiante *e);

/* Valida id, nombre, carrera y activo (RN-09/RN-10). */
int estudiante_validar(const Estudiante *es, Error *err);

/* Crea un estudiante activo (RN-10). El id lo valida el llamador. */
int estudiante_crear(Estudiantes *c, const char *nombre, const char *carrera,
                     int id, Error *err);

/* Actualiza nombre, carrera y activo conservando el id.
 * Impide desactivar con prestamos ACTIVO (RN-11). */
int estudiante_editar(Estudiantes *c, const Prestamos *p, ptrdiff_t idx,
                      const Estudiante *nuevo, Error *err);

/* Elimina salvo que aparezca en cualquier prestamo (RN-12). */
int estudiante_eliminar(Estudiantes *c, const Prestamos *p, ptrdiff_t idx,
                        Error *err);

/* 1 si el estudiante tiene algun prestamo ACTIVO. */
int estudiante_tiene_prestamos_activos(const Prestamos *p, int estudiante_id);

#endif /* BIB_ESTUDIANTE_H */
