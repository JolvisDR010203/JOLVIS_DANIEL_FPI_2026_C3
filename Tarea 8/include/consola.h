#ifndef BIB_CONSOLA_H
#define BIB_CONSOLA_H

#include <stddef.h>

/* Capa de consola: UTF-8, ANSI/VT, tamano de terminal y estilos.
 *
 * En Windows habilita la pagina de codigos UTF-8 y, si el terminal lo
 * soporta, el procesamiento de secuencias ANSI (VT). Si no hay soporte
 * VT o el usuario pasa --no-color, los estilos se convierten en no-ops.
 * El modo --ascii se expone con consola_es_ascii() para que la TUI
 * elija caracteres de caja alternativos.
 */

typedef enum {
    CONSOLA_NORMAL = 0,
    CONSOLA_NEGRITA,
    CONSOLA_INVERSO,
    CONSOLA_ROJO,
    CONSOLA_VERDE,
    CONSOLA_AMARILLO,
    CONSOLA_CIAN,
    CONSOLA_GRIS
} ConsolaEstilo;

typedef struct {
    int ascii;     /* 1 = sustituir caracteres de caja Unicode */
    int sin_color; /* 1 = desactivar secuencias de color ANSI */
} ConsolaOpciones;

/* Inicializa codificacion y modo de consola. Devuelve 0 siempre; las
 * capacidades no disponibles se degradan de forma segura. */
int consola_iniciar(const ConsolaOpciones *op);

/* Restaura el estado de la terminal (estilos, cursor). Idempotente. */
void consola_restaurar(void);

/* Tamano visible del terminal; usa 80x24 si no se puede consultar. */
void consola_tamano(int *ancho, int *alto);

void consola_limpiar(void);
void consola_mover(int fila, int col); /* 1-based */

/* Pantalla virtual: las funciones de dibujo escriben en un buffer y
 * consola_presentar() envia solo las celdas que cambiaron. Evita el
 * parpadeo de borrar/redibujar todo y elimina residuos de modales. */
void consola_pantalla_ajustar(int ancho, int alto);
void consola_pantalla_limpiar(void);
void consola_escribir(const char *texto);
void consola_escribir_bytes(const char *texto, size_t largo);
void consola_espacios(int n);
void consola_presentar(void);

/* Muestra u oculta el cursor cuando el terminal soporta VT. */
void consola_cursor(int visible);

void consola_estilo(ConsolaEstilo estilo);
void consola_estilo_reset(void);

int consola_es_ascii(void);
int consola_hay_color(void);

#endif /* BIB_CONSOLA_H */
