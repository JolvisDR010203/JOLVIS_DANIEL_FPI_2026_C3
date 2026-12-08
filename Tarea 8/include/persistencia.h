#ifndef BIB_PERSISTENCIA_H
#define BIB_PERSISTENCIA_H

#include "app.h"

/* Persistencia JSON (spec 6).
 *
 * Formato: UTF-8 sin BOM, 2 espacios de indentacion, orden de claves estable.
 * Escritura atomica mediante <ruta>.tmp y conservacion de <ruta>.bak con la
 * ultima version valida.
 *
 * Modo solo lectura: si la carga falla por JSON corrupto o incoherente, la
 * aplicacion queda en solo lectura y toda escritura se rechaza con
 * ERR_REGLA_NEGOCIO, de modo que nunca se sobrescribe el archivo original.
 */

/* Carga app->ruta_datos en app.
 *
 * - Archivo inexistente: deja las colecciones vacias y mensaje "Nuevo" (OK).
 * - Archivo vacio o JSON invalido/incoherente: app->solo_lectura = 1,
 *   colecciones vacias, ERR_JSON (o ERR_IO si excede 64 MiB).
 * - Archivo valido: reemplaza las colecciones, solo_lectura = 0 y mensaje
 *   "Cargado (n libros, m prestamos)".
 *
 * En todos los casos el estado anterior queda consistente y sin fugas.
 */
int persistencia_cargar(App *app, Error *e);

/* Escritura atomica del estado actual.
 *
 * Verifica INV-01..07 y que los textos sean persistibles antes de tocar el
 * archivo. Respeta solo_lectura (ERR_REGLA_NEGOCIO). No modifica `app`.
 */
int persistencia_guardar(const App *app, Error *e);

/* Guardado automatico (DD-02): si hay_cambios == 0 no hace nada y devuelve OK.
 * Si la escritura tiene exito deja hay_cambios = 0; si falla lo conserva.
 * En solo_lectura devuelve ERR_REGLA_NEGOCIO. */
int persistencia_autoguardar(App *app, Error *e);

/* Guardado manual ([S]): escribe aunque hay_cambios == 0 y limpia el flag.
 * En solo_lectura devuelve ERR_REGLA_NEGOCIO. */
int persistencia_guardar_manual(App *app, Error *e);

/* Verifica INV-01..07 sobre el estado en memoria.
 * Devuelve OK o ERR_JSON con el detalle de la primera violacion. */
int persistencia_verificar(const App *app, Error *e);

/* INV-04: todo libro_id/estudiante_id/empleado_id de un prestamo existe.
 * Devuelve OK o ERR_JSON. */
int persistencia_validar_referencias(const App *app, Error *e);

#endif /* BIB_PERSISTENCIA_H */
