#ifndef BIB_FECHA_H
#define BIB_FECHA_H

#include "error.h"

/* Fechas civiles en formato estricto "AAAA-MM-DD".
 *
 * No se usa time_t para comparar ni sumar: la aritmetica se hace con el
 * algoritmo de dias civiles (Howard Hinnant), independiente de la zona
 * horaria y del horario de verano. time_t solo se emplea en fecha_hoy().
 */

#define FECHA_LONGITUD 10
#define FECHA_BUFFER   11 /* 10 caracteres + '\0' */

/* 1 si el anio es bisiesto (calendario gregoriano). */
int fecha_es_bisiesto(int anio);

/* Dias del mes (28..31) o 0 si el mes es invalido. */
int fecha_dias_del_mes(int anio, int mes);

/* 1 si s cumple "AAAA-MM-DD", anio 1900..9999 y dia existente. */
int fecha_valida(const char *s);

/* Compara cronologicamente: -1 si a<b, 0 si a==b, 1 si a>b.
 * Devuelve -2 si a o b no son fechas validas. */
int fecha_comparar(const char *a, const char *b);

/* Escribe en out la fecha base + dias (dias puede ser negativo).
 * Devuelve OK o ERR_VALIDACION si base es invalida o el resultado
 * sale del rango 1900-01-01 .. 9999-12-31. */
int fecha_sumar_dias(const char *base, int dias, char out[FECHA_BUFFER]);

/* Fecha local actual en out. Devuelve OK o ERR_IO. */
int fecha_hoy(char out[FECHA_BUFFER]);

#endif /* BIB_FECHA_H */
