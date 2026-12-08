#include "libro.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"
#include "validacion.h"

/* --- Coleccion ----------------------------------------------------------- */

int libros_init(Libros *c)
{
    if (c == NULL) {
        return ERR_VALIDACION;
    }

    c->items = NULL;
    c->len = 0;
    c->cap = 0;

    if (bib_crecer((void **)&c->items, &c->cap, 1, sizeof *c->items) != OK) {
        return ERR_MEMORIA;
    }
    return OK;
}

void libro_free(Libro *l)
{
    if (l == NULL) {
        return;
    }
    free(l->titulo);
    free(l->autor);
    l->titulo = NULL;
    l->autor = NULL;
}

int libros_push(Libros *c, const Libro *v)
{
    char *titulo;
    char *autor;

    if (c == NULL || v == NULL || v->titulo == NULL || v->autor == NULL) {
        return ERR_VALIDACION;
    }

    titulo = bib_strdup(v->titulo);
    if (titulo == NULL) {
        return ERR_MEMORIA;
    }
    autor = bib_strdup(v->autor);
    if (autor == NULL) {
        free(titulo);
        return ERR_MEMORIA;
    }

    if (bib_crecer((void **)&c->items, &c->cap, c->len + 1,
                   sizeof *c->items) != OK) {
        free(titulo);
        free(autor);
        return ERR_MEMORIA;
    }

    c->items[c->len].id = v->id;
    c->items[c->len].titulo = titulo;
    c->items[c->len].autor = autor;
    c->items[c->len].cantidad_total = v->cantidad_total;
    c->items[c->len].cantidad_disponible = v->cantidad_disponible;
    c->len++;
    return OK;
}

Libro *libros_at(Libros *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

const Libro *libros_at_const(const Libros *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

ptrdiff_t libros_find_id(const Libros *c, int id)
{
    size_t i;

    if (c == NULL) {
        return -1;
    }
    for (i = 0; i < c->len; i++) {
        if (c->items[i].id == id) {
            return (ptrdiff_t)i;
        }
    }
    return -1;
}

int libros_remove_at(Libros *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return ERR_VALIDACION;
    }

    libro_free(&c->items[i]);
    if (i + 1 < c->len) {
        memmove(&c->items[i], &c->items[i + 1],
                (c->len - i - 1) * sizeof *c->items);
    }
    c->len--;
    return OK;
}

void libros_free(Libros *c)
{
    size_t i;

    if (c == NULL) {
        return;
    }
    for (i = 0; i < c->len; i++) {
        libro_free(&c->items[i]);
    }
    free(c->items);
    c->items = NULL;
    c->len = 0;
    c->cap = 0;
}

int libros_next_id(const Libros *c)
{
    size_t i;
    int maximo = 0;

    if (c == NULL) {
        return 1;
    }
    for (i = 0; i < c->len; i++) {
        if (c->items[i].id > maximo) {
            maximo = c->items[i].id;
        }
    }
    return (maximo < INT_MAX) ? maximo + 1 : INT_MAX;
}

/* --- Reglas del catalogo ------------------------------------------------- */

int libro_validar(const Libro *l, Error *e)
{
    if (l == NULL) {
        error_set(e, ERR_VALIDACION, "el libro no puede ser nulo");
        return ERR_VALIDACION;
    }
    if (l->id <= 0) {
        error_set(e, ERR_VALIDACION, "el id del libro debe ser mayor que cero");
        return ERR_VALIDACION;
    }
    if (validacion_texto(l->titulo, "titulo", BIB_TEXTO_MAX, e) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(l->autor, "autor", BIB_TEXTO_MAX, e) != OK) {
        return ERR_VALIDACION;
    }
    if (l->cantidad_total < 0) {
        error_set(e, ERR_VALIDACION,
                  "la cantidad total no puede ser negativa");
        return ERR_VALIDACION;
    }
    if (l->cantidad_disponible < 0 ||
        l->cantidad_disponible > l->cantidad_total) {
        error_set(e, ERR_VALIDACION,
                  "la cantidad disponible debe estar entre 0 y la total");
        return ERR_VALIDACION;
    }
    return OK;
}

int libro_crear(Libros *c, const char *titulo, const char *autor,
                int total, int id, Error *e)
{
    Libro nuevo;
    int r;

    if (c == NULL) {
        error_set(e, ERR_VALIDACION, "la coleccion de libros es nula");
        return ERR_VALIDACION;
    }
    if (id <= 0) {
        error_set(e, ERR_VALIDACION, "el id del libro debe ser mayor que cero");
        return ERR_VALIDACION;
    }
    if (total < 0) {
        error_set(e, ERR_VALIDACION, "la cantidad total no puede ser negativa");
        return ERR_VALIDACION;
    }
    if (validacion_texto(titulo, "titulo", BIB_TEXTO_MAX, e) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(autor, "autor", BIB_TEXTO_MAX, e) != OK) {
        return ERR_VALIDACION;
    }
    if (libros_find_id(c, id) >= 0) {
        error_set(e, ERR_DUPLICADO, "ya existe un libro con el id %d", id);
        return ERR_DUPLICADO;
    }

    memset(&nuevo, 0, sizeof nuevo);
    nuevo.id = id;
    nuevo.titulo = (char *)titulo;
    nuevo.autor = (char *)autor;
    nuevo.cantidad_total = total;
    nuevo.cantidad_disponible = total;

    r = libros_push(c, &nuevo);
    if (r != OK) {
        error_set(e, ERR_MEMORIA, "sin memoria para agregar el libro");
        return ERR_MEMORIA;
    }

    error_limpiar(e);
    return OK;
}

int libro_editar(Libros *c, ptrdiff_t idx, const Libro *nuevo, Error *e)
{
    Libro *actual;
    char *titulo;
    char *autor;
    int prestados;

    if (c == NULL || nuevo == NULL || idx < 0 ||
        (size_t)idx >= c->len) {
        error_set(e, ERR_NO_ENCONTRADO, "libro no encontrado");
        return ERR_NO_ENCONTRADO;
    }

    actual = &c->items[idx];

    if (validacion_texto(nuevo->titulo, "titulo", BIB_TEXTO_MAX, e) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(nuevo->autor, "autor", BIB_TEXTO_MAX, e) != OK) {
        return ERR_VALIDACION;
    }
    if (nuevo->cantidad_total < 0) {
        error_set(e, ERR_VALIDACION, "la cantidad total no puede ser negativa");
        return ERR_VALIDACION;
    }

    prestados = actual->cantidad_total - actual->cantidad_disponible;
    if (prestados < 0) {
        prestados = 0;
    }
    if (nuevo->cantidad_total < prestados) {
        error_set(e, ERR_REGLA_NEGOCIO,
                  "el total no puede ser menor que los %d prestamos activos",
                  prestados);
        return ERR_REGLA_NEGOCIO;
    }

    titulo = bib_strdup(nuevo->titulo);
    if (titulo == NULL) {
        error_set(e, ERR_MEMORIA, "sin memoria para editar el libro");
        return ERR_MEMORIA;
    }
    autor = bib_strdup(nuevo->autor);
    if (autor == NULL) {
        free(titulo);
        error_set(e, ERR_MEMORIA, "sin memoria para editar el libro");
        return ERR_MEMORIA;
    }

    free(actual->titulo);
    free(actual->autor);
    actual->titulo = titulo;
    actual->autor = autor;
    actual->cantidad_total = nuevo->cantidad_total;
    actual->cantidad_disponible = nuevo->cantidad_total - prestados;
    /* El id nunca cambia al editar (RN-01). */

    error_limpiar(e);
    return OK;
}

int libro_eliminar(Libros *c, const Prestamos *p, ptrdiff_t idx, Error *e)
{
    size_t i;

    if (c == NULL || idx < 0 || (size_t)idx >= c->len) {
        error_set(e, ERR_NO_ENCONTRADO, "libro no encontrado");
        return ERR_NO_ENCONTRADO;
    }

    if (p != NULL) {
        for (i = 0; i < p->len; i++) {
            if (p->items[i].libro_id == c->items[idx].id) {
                error_set(e, ERR_REGLA_NEGOCIO,
                          "el libro tiene prestamos registrados; "
                          "considere poner la cantidad total en cero");
                return ERR_REGLA_NEGOCIO;
            }
        }
    }

    return libros_remove_at(c, (size_t)idx);
}

int libro_prestados_activos(const Prestamos *p, int libro_id)
{
    size_t i;
    int total = 0;

    if (p == NULL) {
        return 0;
    }
    for (i = 0; i < p->len; i++) {
        if (p->items[i].libro_id == libro_id &&
            p->items[i].estado == PRESTAMO_ACTIVO) {
            total++;
        }
    }
    return total;
}
