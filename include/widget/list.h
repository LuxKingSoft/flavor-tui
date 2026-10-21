#ifndef FLAVOR_LIST_H
#define FLAVOR_LIST_H

#include "core/error.h"
#include "widget.h"
#include "scrollbar.h"

/*
 * widget/list.h - Scrollable list of strings.
 *
 * A listview with keyboard and mouse navigation, a built-in scrollbar,
 * and separate cursor / selected states.
 *
 * Cursor vs. selected:
 *   - `cursor` is the item under the keyboard or mouse pointer. It
 *     moves freely with arrows, page keys, and hovering.
 *   - `selected` is the item the user has committed to (Enter or
 *     click). It stays put when the cursor moves away.
 *
 *   Both are drawn with different styles, so the user can see at a
 *   glance where the cursor is and what was chosen. If the cursor is
 *   over the selected item, the cursor style wins (the item is being
 *   hovered right now).
 *
 *   tui_list_get_selected_index() / _text() return the selected item,
 *   not the cursor. This matches the mental model of "what did the
 *   user choose", independent of where they are looking.
 *
 * Focus:
 *   Keyboard input is ignored unless `base.focused` is set. The
 *   containing widget (window, layout, form) is responsible for
 *   setting it as focus moves with Tab or mouse clicks.
 *
 * Memory:
 *   The list owns copies of every string passed to tui_list_add().
 *   Callers may free their originals immediately. Use
 *   tui_list_clear() to drop all items without destroying the list.
 */

typedef struct tui_list {
	tui_widget  base;

	/* --- Items --------------------------------------------------- */
	char      **items;          /* owned strings                       */
	int         count;
	int         cap;

	/* --- Cursor and selection ------------------------------------ */
	int         cursor;         /* item under keyboard/mouse, -1 = none */
	int         selected;       /* committed item, -1 = none           */
	int         scroll_top;     /* index of first visible item         */

	/* --- Scrollbar ----------------------------------------------- */
	int            scrollbar_hover;   /* legacy; kept for ABI stability */
	tui_scrollbar *scrollbar;

	/* --- Styles -------------------------------------------------- */
	tui_style   item_style;
	tui_style   cursor_style;   /* hover / keyboard navigation         */
	tui_style   selected_style; /* committed selection                 */

	tui_style   scrollbar_track_style;
	tui_style   scrollbar_thumb_style;
	tui_style   scrollbar_btn_style;
	tui_style   scrollbar_btn_hover_style;

	/* --- Activation callback ------------------------------------ */
	void      (*on_activate)(struct tui_list *self, int index,
							 void *user);
	void       *on_activate_user;
} tui_list;

/*
 * tui_list_new - Allocate an empty list. Returns NULL on OOM.
 */
tui_list *tui_list_new(void);

/*
 * tui_list_add - Append a copy of `text`.
 * Returns FLV_OK or FLV_NO_MEMORY. The list's initial cursor is set
 * to the first added item automatically.
 */
flavor_error tui_list_add(tui_list *l, const char *text);

/*
 * tui_list_clear - Remove every item. Does not free the list itself.
 * Resets cursor, selected, and scroll position.
 */
void tui_list_clear(tui_list *l);

/*
 * tui_list_set_on_activate - Register the callback fired on Enter or
 * click. The callback receives the committed index, not the cursor.
 */
void tui_list_set_on_activate(tui_list *l,
							  void (*cb)(tui_list *self, int index,
										 void *user),
							  void *user);

/*
 * tui_list_get_selected_index - The committed item, or -1.
 */
int tui_list_get_selected_index(const tui_list *l);

/*
 * tui_list_get_selected_text - The committed item's string, or NULL.
 * The pointer remains valid until the next mutation of the list.
 */
const char *tui_list_get_selected_text(const tui_list *l);

#endif /* FLAVOR_LIST_H */
