#include "fecha.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

/* Dias civiles (Howard Hinnant): numero de dias desde 1970-01-01. */
static long long dias_desde_civil(int anio, int mes, int dia)
{
    long long era;
    long long yoe;
    long long doy;
    long long doe;

    anio -= (mes <= 2) ? 1 : 0;

    era = (anio >= 0 ? anio : anio - 399) / 400;
    yoe = anio - era * 400;                                   /* 0..399 */
    doy = (153 * (mes + (mes > 2 ? -3 : 9)) + 2) / 5 + dia - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;              /* 0..146096 */

    return era * 146097 + doe - 719468;
}

static void civil_desde_dias(long long z, int *anio, int *mes, int *dia)
{
    long long era;
    long long doe;
    long long yoe;
    long long anio_civil;
    long long doy;
    long long mp;
    int m;
    int d;

    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = z - era * 146097;                                   /* 0..146096 */
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    anio_civil = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1);
    m = (int)(mp + (mp < 10 ? 3 : -9));
    anio_civil += (m <= 2) ? 1 : 0;

    if (anio != NULL) {
        *anio = (int)anio_civil;
    }
    if (mes != NULL) {
        *mes = m;
    }
    if (dia != NULL) {
        *dia = d;
    }
}

static int es_digito(char c)
{
    return (c >= '0' && c <= '9');
}

/* Descompone una fecha valida; devuelve 1 si cumple el formato estricto. */
static int descomponer(const char *s, int *anio, int *mes, int *dia)
{
    int a;
    int m;
    int d;
    int i;

    if (s == NULL || strlen(s) != FECHA_LONGITUD) {
        return 0;
    }

    for (i = 0; i < FECHA_LONGITUD; i++) {
        if (i == 4 || i == 7) {
            if (s[i] != '-') {
                return 0;
            }
        } else if (!es_digito(s[i])) {
            return 0;
        }
    }

    a = (s[0] - '0') * 1000 + (s[1] - '0') * 100 +
        (s[2] - '0') * 10 + (s[3] - '0');
    m = (s[5] - '0') * 10 + (s[6] - '0');
    d = (s[8] - '0') * 10 + (s[9] - '0');

    if (a < 1900 || a > 9999) {
        return 0;
    }
    if (m < 1 || m > 12) {
        return 0;
    }
    if (d < 1 || d > fecha_dias_del_mes(a, m)) {
        return 0;
    }

    if (anio != NULL) {
        *anio = a;
    }
    if (mes != NULL) {
        *mes = m;
    }
    if (dia != NULL) {
        *dia = d;
    }
    return 1;
}

int fecha_es_bisiesto(int anio)
{
    return (anio % 4 == 0 && anio % 100 != 0) || (anio % 400 == 0);
}

int fecha_dias_del_mes(int anio, int mes)
{
    static const int dias[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };

    if (mes < 1 || mes > 12) {
        return 0;
    }
    if (mes == 2 && fecha_es_bisiesto(anio)) {
        return 29;
    }
    return dias[mes - 1];
}

int fecha_valida(const char *s)
{
    return descomponer(s, NULL, NULL, NULL);
}

int fecha_comparar(const char *a, const char *b)
{
    int anio_a;
    int mes_a;
    int dia_a;
    int anio_b;
    int mes_b;
    int dia_b;

    if (!descomponer(a, &anio_a, &mes_a, &dia_a) ||
        !descomponer(b, &anio_b, &mes_b, &dia_b)) {
        return -2;
    }

    if (anio_a != anio_b) {
        return (anio_a < anio_b) ? -1 : 1;
    }
    if (mes_a != mes_b) {
        return (mes_a < mes_b) ? -1 : 1;
    }
    if (dia_a != dia_b) {
        return (dia_a < dia_b) ? -1 : 1;
    }
    return 0;
}

int fecha_sumar_dias(const char *base, int dias, char out[FECHA_BUFFER])
{
    int anio;
    int mes;
    int dia;
    long long z;
    int nuevo_anio;
    int nuevo_mes;
    int nuevo_dia;

    if (out == NULL || !descomponer(base, &anio, &mes, &dia)) {
        return ERR_VALIDACION;
    }

    z = dias_desde_civil(anio, mes, dia) + (long long)dias;
    civil_desde_dias(z, &nuevo_anio, &nuevo_mes, &nuevo_dia);

    if (nuevo_anio < 1900 || nuevo_anio > 9999) {
        return ERR_VALIDACION;
    }

    snprintf(out, FECHA_BUFFER, "%04d-%02d-%02d",
             nuevo_anio, nuevo_mes, nuevo_dia);
    return OK;
}

int fecha_hoy(char out[FECHA_BUFFER])
{
    time_t ahora;
    struct tm tm_local;
    int anio;
    int mes;
    int dia;

    if (out == NULL) {
        return ERR_IO;
    }

    ahora = time(NULL);
    if (ahora == (time_t)-1) {
        return ERR_IO;
    }

    {
        struct tm *tmp = localtime(&ahora);
        if (tmp == NULL) {
            return ERR_IO;
        }
        tm_local = *tmp;
    }

    anio = tm_local.tm_year + 1900;
    mes = tm_local.tm_mon + 1;
    dia = tm_local.tm_mday;

    if (anio < 1900 || anio > 9999 ||
        mes < 1 || mes > 12 ||
        dia < 1 || dia > 31) {
        return ERR_IO;
    }

    snprintf(out, FECHA_BUFFER, "%04d-%02d-%02d", anio, mes, dia);
    return OK;
}
