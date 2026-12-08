#ifndef BIB_APP_FORMULARIOS_H
#define BIB_APP_FORMULARIOS_H

#include "app.h"

/* Formularios concretos de la vista activa (F7).
 *
 * Cada funcion devuelve 0 para continuar en el bucle TUI o -1 si el usuario
 * pulso Ctrl+C y debe iniciarse la salida segura.
 */

int app_form_libro(App *app, int nuevo);
int app_form_estudiante(App *app, int nuevo);
int app_form_empleado(App *app, int nuevo);
int app_form_prestamo(App *app);

int app_baja_libro(App *app);
int app_baja_estudiante(App *app);
int app_baja_empleado(App *app);
int app_baja_prestamo(App *app);
int app_devolucion(App *app);

#endif /* BIB_APP_FORMULARIOS_H */
