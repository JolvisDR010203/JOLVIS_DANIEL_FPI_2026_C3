#ifndef BIB_MODELO_H
#define BIB_MODELO_H

#include <stddef.h>

#include "error.h"
#include "fecha.h"

/* Modelo de datos de la biblioteca (v1.0).
 *
 * Este header define unicamente los tipos base y las colecciones dinamicas.
 * Las operaciones se declaran en el header de cada entidad (libro.h,
 * estudiante.h, empleado.h, prestamo.h), que incluyen este archivo.
 *
 * CodigoError se define en error.h para que todo el proyecto comparta los
 * mismos codigos.
 */

typedef enum {
    PRESTAMO_ACTIVO   = 0,
    PRESTAMO_DEVUELTO = 1
} EstadoPrestamo;

typedef struct {
    int   id;                  /* > 0, unico */
    char *titulo;              /* heap, no NULL, no vacio */
    char *autor;               /* heap, no NULL, no vacio */
    int   cantidad_total;      /* >= 0 */
    int   cantidad_disponible; /* 0 <= x <= cantidad_total */
} Libro;

typedef struct {
    int   id;      /* > 0, unico */
    char *nombre;  /* heap, no NULL, no vacio */
    char *carrera; /* heap, no NULL, no vacio */
    int   activo;  /* 1 | 0 */
} Estudiante;

typedef struct {
    int   id;     /* > 0, unico */
    char *nombre; /* heap, no NULL, no vacio */
    char *rol;    /* heap, no NULL, no vacio */
    int   activo; /* 1 | 0 */
} Empleado;

typedef struct {
    int            id;              /* > 0, unico */
    int            libro_id;
    int            estudiante_id;
    int            empleado_id;
    char           fecha_prestamo[FECHA_BUFFER];   /* "AAAA-MM-DD" */
    char           fecha_limite[FECHA_BUFFER];
    char           fecha_devolucion[FECHA_BUFFER]; /* "" si ACTIVO */
    EstadoPrestamo estado;
} Prestamo;

/* Colecciones dinamicas: un tipo por entidad, sin void* para conservar el
 * tipado. Invariante: len <= cap y (cap == 0) == (items == NULL). */

typedef struct {
    Libro  *items;
    size_t  len;
    size_t  cap;
} Libros;

typedef struct {
    Estudiante *items;
    size_t      len;
    size_t      cap;
} Estudiantes;

typedef struct {
    Empleado *items;
    size_t    len;
    size_t    cap;
} Empleados;

typedef struct {
    Prestamo *items;
    size_t    len;
    size_t    cap;
} Prestamos;

/* Capacidad inicial comun a todas las colecciones (spec 5.3): 8 elementos.
 * La aplica bib_crecer() al primer crecimiento. */

#endif /* BIB_MODELO_H */
