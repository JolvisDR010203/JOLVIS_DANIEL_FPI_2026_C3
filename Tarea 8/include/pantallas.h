#ifndef BIB_PANTALLAS_H
#define BIB_PANTALLAS_H

#include "app.h"
#include "tui.h"

/* Pantallas de la TUI (spec 8.4 y 8.5).
 *
 * Cada funcion asume que tui_dibujar() ya fijo app->terminal_ancho/alto y
 * que el terminal cumple el tamano minimo.
 */

/* Vista principal: menu + tabla de libros y prestamos. */
void pantalla_principal(App *app);

/* Vista de gestion de una coleccion (libros, estudiantes, empleados o
 * prestamos). */
void pantalla_lista(App *app, Vista v);

/* Aviso de terminal demasiado pequeno; se redibuja hasta que se agrande. */
void pantalla_aviso(App *app, int ancho, int alto);

#endif /* BIB_PANTALLAS_H */
