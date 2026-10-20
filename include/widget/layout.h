#ifndef TUI_LAYOUT_H
#define TUI_LAYOUT_H

#include "core/error.h"
#include "widget.h"

typedef enum {
	TUI_LAYOUT_VERTICAL,
	TUI_LAYOUT_HORIZONTAL
} tui_layout_dir;

typedef struct tui_layout {
	tui_widget     base;
	tui_layout_dir dir;

	tui_widget   **children;
	int            nchildren;
	int            cap;

	int            margin;  /* Margen exterior (arriba/abajo/izq/der) */
	int            spacing; /* Espacio entre cada hijo               */
	int            focused_index;
} tui_layout;

tui_layout *tui_layout_new(tui_layout_dir dir);

flavor_error tui_layout_add(tui_layout *l, tui_widget *child);

/* Configuración */
void tui_layout_config(tui_layout *l, int margin, int spacing);

#endif
