#ifndef BIB_APP_H
#define BIB_APP_H

#include "modelo.h"

/* Identidad, opciones por defecto y estado en memoria de la aplicacion. */

#define BIB_NOMBRE                  "SISTEMA DE GESTION DE BIBLIOTECA"
#define BIB_VERSION                 "1.0"

#define BIB_RUTA_DATOS_DEFECTO      "data/biblioteca.json"

#define BIB_DIAS_PRESTAMO_DEFECTO   23
#define BIB_DIAS_PRESTAMO_MIN       1
#define BIB_DIAS_PRESTAMO_MAX       365

#define BIB_MENSAJE_MAX             256
#define BIB_FILTRO_MAX              128

/* Punto de entrada del menu / vista activa (ampliado en F6). */
typedef enum {
    VISTA_PRINCIPAL = 0,
    VISTA_LIBROS,
    VISTA_ESTUDIANTES,
    VISTA_EMPLEADOS,
    VISTA_PRESTAMOS
} Vista;

/* Estado completo de la sesion (spec 9.3).
 *
 * Propiedad: app_free() libera las cuatro colecciones y ruta_datos.
 */
typedef struct {
    Libros      libros;
    Estudiantes estudiantes;
    Empleados   empleados;
    Prestamos   prestamos;

    char *ruta_datos;      /* heap; BIB_RUTA_DATOS_DEFECTO si no hay --data */

    int dias_prestamo;     /* 1..365, 23 por defecto */
    int solo_lectura;      /* 1 tras error de carga */
    int hay_cambios;       /* cambios sin guardar */

    Vista vista_actual;
    int   fila_menu;
    int   fila_tabla;
    int   offset_tabla;
    int   foco_derecho;    /* 1 = el panel de la tabla tiene el foco */
    char  filtro[BIB_FILTRO_MAX];
    char  mensaje[BIB_MENSAJE_MAX];
    char  detalle_carga[BIB_MENSAJE_MAX]; /* detalle del fallo de carga ([H]) */

    int terminal_ancho;
    int terminal_alto;
} App;

/* Inicializa el estado vacio con la ruta por defecto.
 * Devuelve OK o ERR_MEMORIA (liberando lo ya reservado). */
int app_init(App *app);

/* Libera colecciones y ruta_datos. Idempotente; acepta NULL. */
void app_free(App *app);

/* Ejecuta el bucle TUI hasta que el usuario salga.
 * Devuelve 0 en salida normal o 130 si se interrumpio con Ctrl+C. */
int app_ejecutar(App *app);

#endif /* BIB_APP_H */
