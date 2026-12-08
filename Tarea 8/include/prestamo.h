#ifndef BIB_PRESTAMO_H
#define BIB_PRESTAMO_H

#include <stddef.h>

#include "modelo.h"

/* Prestamos y reglas RN-13..RN-20.
 *
 * El modulo modifica el inventario del libro de forma coordinada con la
 * coleccion: prestamo_crear() descuenta una unidad disponible y
 * prestamo_devolver() la devuelve sin superar cantidad_total.
 */

/* Plazo por defecto y rango configurable (DD-04, RN-15). */
#define PRESTAMO_DIAS_DEFECTO 23
#define PRESTAMO_DIAS_MIN     1
#define PRESTAMO_DIAS_MAX     365

int prestamos_init(Prestamos *c);
int prestamos_push(Prestamos *c, const Prestamo *v);
Prestamo *prestamos_at(Prestamos *c, size_t i);
const Prestamo *prestamos_at_const(const Prestamos *c, size_t i);
ptrdiff_t prestamos_find_id(const Prestamos *c, int id);
int prestamos_remove_at(Prestamos *c, size_t i);
void prestamos_free(Prestamos *c);
int prestamos_next_id(const Prestamos *c);

/* Prestamo no posee memoria dinamica; la funcion existe por simetria de la
 * API de colecciones y no libera el struct. Acepta NULL. */
void prestamo_free(Prestamo *p);

/* INV-05/INV-06: ids > 0, fechas validas y coherentes con el estado. */
int prestamo_validar(const Prestamo *p, Error *e);

/* Registra un prestamo ACTIVO con id = prestamos_next_id().
 *
 * Exige libro con disponibilidad, estudiante y empleado existentes y
 * activos (RN-13), fechas validas y fecha_limite >= fecha_prestamo (RN-14)
 * y ausencia de otro prestamo ACTIVO del mismo libro para el mismo
 * estudiante (RN-20). Si todo va bien descuenta una unidad disponible
 * (RN-16). No modifica nada si devuelve error.
 */
int prestamo_crear(Prestamos *p, Libros *l, const Estudiantes *e,
                   const Empleados *m, int libro_id, int estudiante_id,
                   int empleado_id, const char *f_ini, const char *f_lim,
                   Error *err);

/* Marca el prestamo como DEVUELTO y registra f_dev (RN-17/RN-18).
 * Si el libro ya esta en el tope de disponibilidad, no lo supera. */
int prestamo_devolver(Prestamos *p, Libros *l, ptrdiff_t idx,
                      const char *f_dev, Error *err);

/* 1 si ya existe un prestamo ACTIVO para el par (libro, estudiante). */
int prestamo_activo_duplicado(const Prestamos *p, int libro_id,
                              int estudiante_id);

/* Escribe en out la fecha_limite = fecha_prestamo + dias.
 * dias debe estar en PRESTAMO_DIAS_MIN..PRESTAMO_DIAS_MAX. */
int prestamo_calcular_limite(const char *fecha_prestamo, int dias,
                             char out[FECHA_BUFFER], Error *e);

/* Calcula fecha_prestamo = hoy y fecha_limite = hoy + dias (RN-15). */
int prestamo_fechas_por_defecto(int dias, char f_ini[FECHA_BUFFER],
                                char f_lim[FECHA_BUFFER], Error *e);

/* 1 si el prestamo esta ACTIVO y su fecha_limite es anterior a hoy.
 * Con fechas invalidas devuelve 0. */
int prestamo_vencido(const Prestamo *p, const char *hoy);

#endif /* BIB_PRESTAMO_H */
