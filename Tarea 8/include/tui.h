#ifndef BIB_TUI_H
#define BIB_TUI_H

#include <stddef.h>

#include "app.h"
#include "consola.h"

/* Capa TUI: geometria, dibujo de texto UTF-8 y marco de la aplicacion.
 *
 * La pantalla completa se redibuja en cada tecla. tui_layout_calcular()
 * reparte el terminal en panel de menu, panel derecho y barra de estado
 * segun la spec 8.2.
 */

#define TUI_ANCHO_MIN        80
#define TUI_ALTO_MIN         24
#define TUI_MENU_ANCHO       26
#define TUI_MENU_ANCHO_GRANDE 30
#define TUI_MENU_UMBRAL      120

typedef struct {
    int ancho, alto;       /* tamano completo del terminal */
    int menu_ancho;        /* interior del panel MENU */
    int divisor_col;       /* columna del separador vertical */
    int derecho_col;       /* primera columna interior del panel derecho */
    int derecho_ancho;     /* ancho interior del panel derecho */
    int area_col;          /* contenido util (1 espacio de margen) */
    int area_ancho;
    int cuerpo_inicio;     /* primera fila del cuerpo */
    int cuerpo_fin;        /* ultima fila del cuerpo (barra de atajos) */
    int filas_tabla;       /* filas de datos visibles */
} TuiLayout;

typedef enum {
    TUI_IZQ = 0,
    TUI_DER,
    TUI_CENTRO
} TuiAlineacion;

/* Ciclo de vida de la capa TUI (cursor). */
int  tui_iniciar(void);
void tui_restaurar(void);

void tui_layout_calcular(int ancho, int alto, TuiLayout *l);
int  tui_tamano_valido(const TuiLayout *l);

/* Redibuja la vista activa y, si el terminal es pequeno, el aviso.
 * Solo compone el fotograma; el llamador debe invocar tui_presentar()
 * antes de esperar entrada. */
void tui_dibujar(App *app);

/* Envia al terminal solo las celdas que cambiaron (sin parpadeo). */
void tui_presentar(void);

/* Espera una tecla y devuelve un codigo TUI_TECLA_* o el caracter ASCII. */
int  tui_leer_tecla(void);

/* Utilidades UTF-8 y de dibujo compartidas con pantallas.c. */
int  tui_utf8_len(const char *texto);
void tui_recortar(const char *texto, int columnas, char *salida,
                  size_t capacidad);
void tui_texto(int fila, int col, const char *texto, int columnas,
               TuiAlineacion alineacion, ConsolaEstilo estilo);
void tui_repetir(int fila, int col, int veces, const char *texto);
void tui_marco(const TuiLayout *l, const char *titulo);
void tui_barra_estado(const App *app, const TuiLayout *l);

/* Codigos devueltos por tui_leer_tecla() para teclas especiales. */
#define TUI_TECLA_NINGUNA   0x000
#define TUI_TECLA_CTRL_C    0x103
#define TUI_TECLA_BACKSPACE 0x108
#define TUI_TECLA_TAB       0x109
#define TUI_TECLA_ENTER     0x10D
#define TUI_TECLA_ESC       0x11B
#define TUI_TECLA_INICIO    0x147
#define TUI_TECLA_FIN       0x14F
#define TUI_TECLA_ARRIBA    0x148
#define TUI_TECLA_ABAJO     0x150
#define TUI_TECLA_REPAG     0x149
#define TUI_TECLA_AVPAG     0x151
#define TUI_TECLA_SUPR      0x153
#define TUI_TECLA_F1        0x13B
#define TUI_TECLA_IZQUIERDA 0x14B
#define TUI_TECLA_DERECHA   0x14D

#endif /* BIB_TUI_H */
