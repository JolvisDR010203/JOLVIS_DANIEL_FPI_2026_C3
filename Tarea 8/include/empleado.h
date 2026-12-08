#ifndef BIB_EMPLEADO_H
#define BIB_EMPLEADO_H

#include <stddef.h>

#include "modelo.h"

/* Coleccion de empleados y reglas RN-09..RN-12.
 *
 * Mismos contratos de memoria que Libros: copia profunda al insertar y
 * liberacion de textos al eliminar o liberar la coleccion.
 */

int empleados_init(Empleados *c);
int empleados_push(Empleados *c, const Empleado *v);
Empleado *empleados_at(Empleados *c, size_t i);
const Empleado *empleados_at_const(const Empleados *c, size_t i);
ptrdiff_t empleados_find_id(const Empleados *c, int id);
int empleados_remove_at(Empleados *c, size_t i);
void empleados_free(Empleados *c);
int empleados_next_id(const Empleados *c);

/* Libera nombre y rol (no el struct). Acepta NULL. */
void empleado_free(Empleado *e);

/* Valida id, nombre, rol y activo (RN-09/RN-10). */
int empleado_validar(const Empleado *em, Error *err);

/* Crea un empleado activo (RN-10). El id lo valida el llamador. */
int empleado_crear(Empleados *c, const char *nombre, const char *rol, int id,
                   Error *err);

/* Actualiza nombre, rol y activo conservando el id.
 * Impide desactivar con prestamos ACTIVO (RN-11). */
int empleado_editar(Empleados *c, const Prestamos *p, ptrdiff_t idx,
                    const Empleado *nuevo, Error *err);

/* Elimina salvo que aparezca en cualquier prestamo (RN-12). */
int empleado_eliminar(Empleados *c, const Prestamos *p, ptrdiff_t idx,
                      Error *err);

/* 1 si el empleado tiene algun prestamo ACTIVO. */
int empleado_tiene_prestamos_activos(const Prestamos *p, int empleado_id);

#endif /* BIB_EMPLEADO_H */
