#ifndef BIB_FORMULARIO_H
#define BIB_FORMULARIO_H

#include <stddef.h>

#include "app.h"
#include "error.h"

/* Formularios, dialogos y ayuda de la TUI (spec 8.8).
 *
 * Un Formulario agrupa campos de texto editables con buffers en el heap
 * (regla 9.2.6): se liberan con formulario_liberar() al cerrar el dialogo.
 * La validacion y la accion de dominio se delegan en un callback para que
 * cada pantalla aplique sus reglas sin duplicar el motor de edicion.
 */

#define FORM_MAX_CAMPOS 8

typedef struct {
    const char *etiqueta; /* texto fijo; no se libera */
    char       *valor;    /* heap, terminado en '\0' */
    size_t      len;
    size_t      cap;
    size_t      cursor;   /* byte de insercion */
    int         numerico; /* solo digitos */
    int         solo_lectura;
} CampoForm;

typedef struct {
    const char *titulo;
    CampoForm  campos[FORM_MAX_CAMPOS];
    int        n;
    int        foco;
    char       error[BIB_ERROR_MSG_MAX]; /* error bajo el formulario */
    void      *contexto;                 /* dato del llamador */
} Formulario;

/* Callback de confirmacion: valida y aplica la accion.
 * Devuelve OK para cerrar el formulario o un CodigoError; en ese caso debe
 * fijar *campo_error (indice del campo culpable, o -1) y describir el
 * problema en e. */
typedef int (*FormularioAccion)(App *app, const Formulario *f,
                                int *campo_error, Error *e);

/* Inicializa un formulario vacio con el titulo indicado. */
void formulario_init(Formulario *f, const char *titulo);

/* Agrega un campo con valor inicial (puede ser NULL). Copia el texto.
 * Devuelve OK o ERR_MEMORIA / ERR_VALIDACION si ya hay FORM_MAX_CAMPOS. */
int formulario_agregar(Formulario *f, const char *etiqueta,
                       const char *valor, int numerico, int solo_lectura);

/* Libera los buffers de todos los campos y deja el formulario vacio. */
void formulario_liberar(Formulario *f);

/* Valor actual de un campo, o "" si el indice no existe. */
const char *formulario_valor(const Formulario *f, int i);

/* Edita el formulario hasta confirmar o cancelar.
 * Devuelve 1 si la accion devolvio OK, 0 si se cancelo y -1 si se pulso
 * Ctrl+C (el llamador debe iniciar la salida segura). */
int formulario_ejecutar(App *app, Formulario *f, FormularioAccion accion);

/* Busqueda incremental en la vista activa (/). Devuelve 1 si se aplico,
 * 0 si se cancelo (restaura el filtro anterior) y -1 con Ctrl+C. */
int formulario_buscar(App *app);

/* Dialogo de confirmacion: 1 = si, 0 = no/Esc, -1 = Ctrl+C. */
int dialogo_confirmar(App *app, const char *pregunta);

/* Dialogo de error con [Enter] para continuar. -1 = Ctrl+C. */
int dialogo_error(App *app, const Error *e);

/* Dialogo de salida con cambios pendientes:
 * 1 = guardar y salir, 2 = descartar, 3 = cancelar, -1 = Ctrl+C. */
int dialogo_salida(App *app);

/* Pantalla de ayuda contextual; espera una tecla. -1 = Ctrl+C. */
int pantalla_ayuda(App *app);

#endif /* BIB_FORMULARIO_H */
