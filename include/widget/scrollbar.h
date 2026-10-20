#ifndef TUI_SCROLLBAR_H
#define TUI_SCROLLBAR_H

#include "widget.h"

typedef enum {
	TUI_SCROLLBAR_VERTICAL,
	TUI_SCROLLBAR_HORIZONTAL
} tui_scrollbar_orientation;

/*
 * Callback invocado cuando el usuario interactúa con la barra.
 * - new_offset: la nueva posición superior (scroll_top) sugerida.
 */
typedef void (*tui_scroll_cb)(void *user, int new_offset);

typedef struct tui_scrollbar {
	tui_widget base;
	tui_scrollbar_orientation orientation;

	/* Estado del contenido (inyectado por el dueño) */
	int total;
	int visible;
	int offset;

	/* Estado interno */
	int is_dragging;
	int drag_start_y;
	int drag_start_offset;
	int hover_part; /* 0=none, 1=up, 2=down, 3=thumb */

	tui_style track_style;
	tui_style thumb_style;
	tui_style btn_style;
	tui_style btn_hover_style;

	tui_scroll_cb on_scroll;
	void         *on_scroll_user;
} tui_scrollbar;

tui_scrollbar *tui_scrollbar_new(tui_scrollbar_orientation dir,
								 tui_scroll_cb cb, void *user);

/* El dueño llama a esto antes de dibujar para mantener el estado sincronizado */
void tui_scrollbar_set_state(tui_scrollbar *sb, int total, int visible, int offset);

#endif /* TUI_SCROLLBAR_H */
