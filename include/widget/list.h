#ifndef TUI_LIST_H
#define TUI_LIST_H

#include "core/error.h"
#include "widget.h"
#include "scrollbar.h"

/*
 * tui/list.h - Scrollable list of strings.
 *
 * Features:
 *   - Vertical list with keyboard navigation (Up/Down/PgUp/PgDn/Home/End).
 *   - A scrollbar on the right edge whose thumb size and position
 *     reflect the visible window over the full item range.
 *   - Optional activation callback invoked when the user presses Enter.
 *
 * The scrollbar is drawn with Unicode block characters:
 *   - Thumb    : U+2588 FULL BLOCK
 *   - Track    : U+2502 BOX DRAWINGS LIGHT VERTICAL
 * This keeps it readable in any monospace font.
 *
 * The list owns copies of the item strings it displays, so callers can
 * free their originals after tui_list_add().
 *
 * Struct tagging note:
 *   The struct is declared with a tag (`struct tui_list`) rather than
 *   as an anonymous struct, because the activation callback needs to
 *   refer to the list type from inside the struct definition. A bare
 *   `struct tui_list *` in the callback parameter list would otherwise
 *   forward-declare a *different*, incompatible type.
 */

typedef struct tui_list {
	tui_widget  base;

	char      **items;          /* owned strings */
	int         count;
	int         cap;

	int         cursor;         /* Índice bajo el foco (teclado/ratón) */
	int         selected;       /* Índice activo (Enter/clic)          */
	int         scroll_top;

	/* Scrollbar hover state: 0=none, 1=up btn, 2=down btn, 3=thumb */
	int         scrollbar_hover;
	tui_scrollbar *scrollbar;

	tui_style   item_style;
	tui_style   cursor_style;   /* Estilo para el hover/navegación */
	tui_style   selected_style; /* Estilo para el ítem activo      */

	tui_style   scrollbar_track_style;
	tui_style   scrollbar_thumb_style;
	tui_style   scrollbar_btn_style;
	tui_style   scrollbar_btn_hover_style;

	void      (*on_activate)(struct tui_list *self, int index, void *user);
	void       *on_activate_user;
} tui_list;

tui_list *tui_list_new(void);

/*
 * tui_list_add - Append a copy of `text`.
 * Returns ERR_OK or ERR_NO_MEMORY.
 */
flavor_error tui_list_add(tui_list *l, const char *text);

/*
 * tui_list_clear - Remove every item. Does not free the list itself.
 */
void tui_list_clear(tui_list *l);

/*
 * tui_list_set_on_activate - Register a callback fired on Enter.
 */
void tui_list_set_on_activate(tui_list *l,
							  void (*cb)(tui_list *self, int index, void *user),
							  void *user);

int tui_list_get_selected_index(const tui_list *l);
const char *tui_list_get_selected_text(const tui_list *l);

#endif /* TUI_LIST_H */
