#ifndef BIB_APP_ACCIONES_H
#define BIB_APP_ACCIONES_H

#include <stddef.h>

#include "app.h"
#include "error.h"

/* Capa de aplicacion sin TUI: mutaciones de negocio, politica de guardado,
 * filtrado de vistas y mensajes de estado.
 *
 * Ninguna funcion imprime por pantalla ni depende del terminal, de modo que
 * las pruebas pueden ejercitarlas sin abrir un TUI. En modo solo lectura las
 * operaciones de escritura devuelven ERR_REGLA_NEGOCIO sin tocar los datos.
 */

/* Copia `texto` en app->mensaje (recortando si hace falta). */
void app_mensaje(App *app, const char *texto);

/* Formatea "Error: <mensaje> (ERR_CODIGO)" en app->mensaje. */
void app_error(App *app, const Error *e);

/* 1 si la sesion admite escrituras. Si no, fija e y el mensaje de estado. */
int app_escribible(App *app, Error *e);

/* Guardado manual ([S]): escribe aunque no haya cambios pendientes. */
int app_guardar_manual(App *app, Error *e);

/* Marca hay_cambios y ejecuta el guardado automatico (DD-02).
 * Devuelve el resultado del guardado; el cambio en memoria se conserva. */
int app_confirmar_cambio(App *app, Error *e);

/* Ajusta fila_tabla/offset_tabla a la cantidad visible de la vista actual. */
void app_ajustar_seleccion(App *app);

/* --- Altas, ediciones y bajas ------------------------------------------- */

int app_libro_alta(App *app, int id, const char *titulo, const char *autor,
                   int total, Error *e);
int app_libro_editar(App *app, ptrdiff_t idx, const char *titulo,
                     const char *autor, int total, Error *e);
int app_libro_eliminar(App *app, ptrdiff_t idx, Error *e);
int app_libro_desactivar(App *app, ptrdiff_t idx, Error *e);

int app_estudiante_alta(App *app, int id, const char *nombre,
                        const char *carrera, Error *e);
int app_estudiante_editar(App *app, ptrdiff_t idx, const char *nombre,
                          const char *carrera, int activo, Error *e);
int app_estudiante_eliminar(App *app, ptrdiff_t idx, Error *e);
int app_estudiante_desactivar(App *app, ptrdiff_t idx, Error *e);

int app_empleado_alta(App *app, int id, const char *nombre, const char *rol,
                      Error *e);
int app_empleado_editar(App *app, ptrdiff_t idx, const char *nombre,
                        const char *rol, int activo, Error *e);
int app_empleado_eliminar(App *app, ptrdiff_t idx, Error *e);
int app_empleado_desactivar(App *app, ptrdiff_t idx, Error *e);

/* Registra un prestamo ACTIVO. dias <= 0 usa app->dias_prestamo. */
int app_prestamo_alta(App *app, int libro_id, int estudiante_id,
                      int empleado_id, int dias, Error *e);

/* Registra la devolucion de un prestamo; fecha NULL usa la fecha de hoy. */
int app_prestamo_devolver(App *app, ptrdiff_t idx, const char *fecha,
                          Error *e);

/* Borrado administrativo de un prestamo (RN-19). Si estaba ACTIVO devuelve
 * el ejemplar al inventario antes de eliminar el registro. */
int app_prestamo_eliminar(App *app, ptrdiff_t idx, Error *e);

/* --- Filtrado de la vista activa ---------------------------------------- */

/* 1 si el registro `idx` de la coleccion de `v` coincide con app->filtro.
 * Filtro vacio coincide con todo. Comparacion ASCII sin distinguir
 * mayusculas sobre id, textos y campos derivados (estado, nombres). */
int app_filtro_coincide(const App *app, Vista v, size_t idx);

/* Cantidad de registros visibles de la vista segun el filtro actual. */
size_t app_total_visible(const App *app, Vista v);

/* Indice real en la coleccion de la fila visible `fila`, o -1. */
ptrdiff_t app_indice_visible(const App *app, Vista v, size_t fila);

/* Limpia el filtro y reinicia la seleccion. */
void app_filtro_limpiar(App *app);

#endif /* BIB_APP_ACCIONES_H */
