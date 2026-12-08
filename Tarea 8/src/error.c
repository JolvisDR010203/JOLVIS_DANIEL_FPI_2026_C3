#include "error.h"

#include <stdarg.h>
#include <stdio.h>

void error_limpiar(Error *e)
{
    if (e == NULL) {
        return;
    }
    e->codigo = OK;
    e->mensaje[0] = '\0';
    e->linea = 0;
    e->columna = 0;
}

void error_set(Error *e, CodigoError codigo, const char *fmt, ...)
{
    if (e == NULL) {
        return;
    }

    e->codigo = codigo;
    e->linea = 0;
    e->columna = 0;

    if (fmt == NULL) {
        e->mensaje[0] = '\0';
        return;
    }

    {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(e->mensaje, sizeof e->mensaje, fmt, ap);
        va_end(ap);
    }

    e->mensaje[sizeof e->mensaje - 1] = '\0';
}

void error_set_posicion(Error *e, int linea, int columna)
{
    if (e == NULL) {
        return;
    }
    e->linea = linea;
    e->columna = columna;
}

const char *error_codigo_nombre(CodigoError codigo)
{
    switch (codigo) {
    case OK:                return "OK";
    case ERR_VALIDACION:    return "ERR_VALIDACION";
    case ERR_DUPLICADO:     return "ERR_DUPLICADO";
    case ERR_NO_ENCONTRADO: return "ERR_NO_ENCONTRADO";
    case ERR_REGLA_NEGOCIO: return "ERR_REGLA_NEGOCIO";
    case ERR_MEMORIA:       return "ERR_MEMORIA";
    case ERR_IO:            return "ERR_IO";
    case ERR_JSON:          return "ERR_JSON";
    default:                return "ERR_DESCONOCIDO";
    }
}
