#include "core/error.h"
#include "core/utf8.h"
#include "event/keys.h"
#include "widget/list.h"
#include <stdlib.h>
#include <string.h>

/*
 * list.c - Implementation of the scrollable list widget.
 *
 * The list manages an array of strings, a cursor index, a selected
 * index, and a scroll offset. It renders only the visible rows,
 * reserving the top and bottom rows for the scrollbar arrows.
 *
 * The list enforces a "follow the cursor" scroll policy: moving the
 * cursor beyond the visible area automatically adjusts the scroll
 * offset. Mouse events are prioritized for the scrollbar and then
 * used to update the cursor.
 */

/*
 * visible_rows - Number of item rows that fit in the list.
 *
 *   The list reserves 2 rows for the scrollbar's arrow buttons:
 *   one at the top, one at the bottom. The scrollbar widget expects
 *   to occupy a full-height column with arrows at the ends.
 */
static int visible_rows(const flv_list *l)
{
	return l->base.rect.h - 2;
}

/*
 * clamp_scroll - Keep the cursor inside the visible window.
 *
 *   This is the "follow the cursor" behavior: when the user presses
 *   Down and the cursor reaches the bottom of the window, we scroll
 *   the view down by one row so the cursor stays visible.
 *
 *   Logic:
 *     If cursor < scroll_top          -> scroll up
 *     If cursor >= scroll_top + rows  -> scroll down
 *     Otherwise: no scroll needed
 *
 *   The result is clamped to [0, count - rows].
 */
static void clamp_scroll(flv_list *l)
{
	int rows = visible_rows(l);

	if (rows <= 0)
	{
		l->scroll_top = 0;
		return;
	}

	if (l->count == 0)
	{
		l->scroll_top = 0;
		return;
	}

	int max_top = l->count - rows;
	if (max_top < 0) max_top = 0;

	if (l->cursor >= 0)
	{
		if (l->cursor < l->scroll_top)
			l->scroll_top = l->cursor;
		if (l->cursor >= l->scroll_top + rows)
			l->scroll_top = l->cursor - rows + 1;
	}

	if (l->scroll_top < 0)       l->scroll_top = 0;
	if (l->scroll_top > max_top) l->scroll_top = max_top;
}

/*
 * on_scrollbar_change - React to a scrollbar drag / click.
 *
 *   The scrollbar has already clamped the offset to the valid range,
 *   so we just apply it. The cursor must follow, otherwise pressing
 *   Up/Down would jump to a position the user cannot see.
 */
static void on_scrollbar_change(void *user, int new_offset)
{
	flv_list *l = (flv_list *)user;
	l->scroll_top = new_offset;
	int rows = visible_rows(l);

	if (l->cursor < l->scroll_top) l->cursor = l->scroll_top;
	if (l->cursor >= l->scroll_top + rows) l->cursor = l->scroll_top + rows - 1;
	if (l->cursor >= l->count) l->cursor = l->count - 1;
}

/*
 * list_draw - Render the list items and scrollbar.
 *
 * Calculates which items are visible based on `scroll_top`, applies
 * the appropriate styles (item, cursor, selected, or disabled), and
 * draws the text. It handles UTF-8 decoding to draw complete
 * characters and clips text to the available width.
 */
static void list_draw(flv_widget *base, flv_canvas *c)
{
	flv_list *l = (flv_list *)base;
	flv_rect  r = l->base.rect;

	if (r.w <= 0 || r.h <= 2) return;

	/*
	 * Layout logic:
	 *   The list draws items from row 1 to row (h - 2).
	 *   Row 0 and row (h - 1) are reserved for the scrollbar arrows.
	 *
	 *   If a scrollbar is needed, the text width is reduced by 1
	 *   column to make room for it.
	 */
	int has_bar = l->count > (r.h - 2);
	/*
	 * Unlike textbox, the list does not set its own clip. It computes
	 * text_w and rows mathematically from the rect, and every drawing
	 * primitive (fill, put) stays inside those bounds. The parent's
	 * clip already covers the rect (containers set it), so adding a
	 * second clip here would be redundant and — in the case of a
	 * parent with per-axis clipping — subtly wrong: the list would
	 * clip to min(rect, parent_clip) but still compute text_w from
	 * the un-clipped rect, leaving an "excess" that the canvas
	 * silently discards. The current approach has no such mismatch.
	 *
	 * If X-scroll is ever added, the fix is to offset each column by
	 * scroll_x and clamp to [0, text_w], NOT to introduce a clip.
	 */
	int text_w  = has_bar ? r.w - 1 : r.w;
	int rows    = r.h - 2;

	for (int i = 0; i < rows; i++)
	{
		int idx = l->scroll_top + i;
		if (idx >= l->count) break;

		/*
		 * Style priority:
		 *   1. If the row is the selected one -> selected style.
		 *   2. If the row is under the cursor  -> cursor style.
		 *
		 *   If both apply to the same row, the cursor wins because
		 *   the user is actively looking at that row right now.
		 */
		flv_style s = l->item_style;
		if (idx == l->selected) s = l->selected_style;
		if (idx == l->cursor)   s = l->cursor_style;

		/* Disabled list: dim every item style. */
		if (!l->base.enabled) s.attrs |= FLV_ATTR_DIM;

		flv_canvas_fill(c, flv_rect_make(r.x, r.y + 1 + i, text_w, 1), ' ', s);

		const char *p = l->items[idx];
		int col = 0;
		while (*p && col < text_w)
		{
			unsigned cp = flv_utf8_decode_next(&p);
			if (cp == 0) break;
			flv_canvas_put(c, r.x + col, r.y + 1 + i, cp, s);
			col++;
		}
	}

	/*
	 * Draw the scrollbar if needed.
	 *   We set its rect and state before drawing so it knows what
	 *   thumb size and position to use.
	 */
	if (has_bar)
	{
		l->scrollbar->base.rect = flv_rect_make(r.x + r.w - 1, r.y, 1, r.h);
		flv_scrollbar_set_state(l->scrollbar, l->count, rows, l->scroll_top);
		flv_widget_draw((flv_widget *)l->scrollbar, c);
	}
}

/*
 * list_handle_key - Process keyboard input.
 *
 * Handles navigation keys (arrows, Page Up/Down, Home/End) to move
 * the cursor and trigger scrolling. Enter commits the cursor as the
 * selection and fires the `on_item_click` callback.
 */
static int list_handle_key(flv_widget *base, int key)
{
	flv_list *l = (flv_list *)base;

	/* Ignore keys unless enabled and focused. Focus is managed by the container. */
	if (!l->base.enabled || !l->base.focused || l->count == 0) return 0;

	int rows = visible_rows(l);
	if (rows <= 0) rows = 1;

	switch (key)
	{
		case FLV_KEY_UP: case 'k':     /* Up */
			if (l->cursor > 0) l->cursor--;
			clamp_scroll(l);
			return 1;
		case FLV_KEY_DOWN: case 'j':   /* Down */
			if (l->cursor + 1 < l->count) l->cursor++;
			clamp_scroll(l);
			return 1;
		case FLV_KEY_PAGE_UP:          /* Page Up */
			l->cursor -= rows;
			if (l->cursor < 0) l->cursor = 0;
			clamp_scroll(l);
			return 1;
		case FLV_KEY_PAGE_DOWN:        /* Page Down */
			l->cursor += rows;
			if (l->cursor >= l->count) l->cursor = l->count - 1;
			clamp_scroll(l);
			return 1;
		case FLV_KEY_HOME:             /* Home */
			l->cursor = 0;
			clamp_scroll(l);
			return 1;
		case FLV_KEY_END:              /* End */
			l->cursor = l->count - 1;
			clamp_scroll(l);
			return 1;
		case FLV_KEY_LINEFEED: case FLV_KEY_ENTER:
			/* Enter commits the cursor position as the new selection. */
			if (l->cursor >= 0)
			{
				l->selected = l->cursor;
				if (l->on_item_click)
					l->on_item_click(l, l->selected, l->on_item_click_user);
			}
			return 1;
	}
	return 0;
}

/*
 * list_handle_mouse - Process mouse input.
 *
 * Gives the scrollbar priority for mouse events. If the event is not
 * consumed by the scrollbar, updates the hover cursor or handles a
 * click to select an item.
 */
static int list_handle_mouse(flv_widget *base, flv_mouse_event ev,
							 int x, int y)
{
	flv_list *l = (flv_list *)base;

	if (!l->base.enabled) return 0;

	/*
	 * Scrollbar priority:
	 *   The scrollbar gets first crack at the event. It may be in
	 *   the middle of a drag and needs to see events even when they
	 *   fall outside its rect.
	 */
	if (l->count > (l->base.rect.h - 2))
	{
		if (flv_widget_handle_mouse((flv_widget *)l->scrollbar, ev, x, y))
			return 1;
	}

	if (!flv_rect_contains(l->base.rect, x, y)) return 0;

	int r_w = l->base.rect.w;
	int r_h = l->base.rect.h;
	int is_scrollbar = (x == l->base.rect.x + r_w - 1) && (l->count > r_h - 2);

	/* Mouse movement / hover */
	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		if (!is_scrollbar)
		{
			int row = y - l->base.rect.y - 1;
			int idx = l->scroll_top + row;
			if (idx >= 0 && idx < l->count)
			{
				if (l->cursor != idx)
				{
					l->cursor = idx;
					return 1;
				}
			}
		}
		return 0;
	}

	/* Click */
	if (ev == FLV_MOUSE_EVENT_CLICK)
	{
		/*
		 * The scrollbar column is not a row: even if the scrollbar didn't
		 * consume the event (e.g. a click on the track that the scrollbar
		 * chose to ignore), the list must not treat it as a cursor click.
		 */
		if (is_scrollbar) return 0;
		int row = y - l->base.rect.y - 1;
		int idx = l->scroll_top + row;
		if (idx >= 0 && idx < l->count)
		{
			l->cursor   = idx;
			l->selected = idx;
			if (l->on_item_click) l->on_item_click(l, l->selected, l->on_item_click_user);
			return 1;
		}
	}
	return 0;
}

/*
 * list_destroy - Free the list and its owned resources.
 *
 * Destroys the internal scrollbar, clears all item strings, frees
 * the items array, and frees the list itself.
 */
static void list_destroy(flv_widget *base)
{
	flv_list *l = (flv_list *)base;
	flv_widget_destroy((flv_widget *)l->scrollbar);
	flv_list_clear(l);
	free(l->items);
	free(l);
}

/*
 * flv_list_new - Allocate and initialize an empty list.
 */
flv_list *flv_list_new(void)
{
	flv_list *l = calloc(1, sizeof(*l));
	if (!l) return NULL;

	l->base.type            = FLV_WIDGET_TYPE_LIST;
	l->base.vt.draw         = list_draw;
	l->base.vt.handle_key   = list_handle_key;
	l->base.vt.handle_mouse = list_handle_mouse;
	l->base.vt.get_children = NULL;
	l->base.vt.destroy      = list_destroy;

	/* Widgets are enabled by default; calloc leaves this at 0. */
	l->base.enabled = 1;
	l->base.tab_stop = 1;

	l->cursor         = -1;
	l->selected       = -1;
	l->scrollbar      = flv_scrollbar_new(FLV_SCROLLBAR_VERTICAL,
										  on_scrollbar_change, l);

	l->item_style     = flv_style_default();
	l->cursor_style   = flv_style_make(15, 4, FLV_ATTR_BOLD); /* White on Blue */
	l->selected_style = flv_style_make(15, 2, FLV_ATTR_BOLD); /* White on Green */

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&l->base);
	l->base.theme.active = l->base.theme.normal;

	return l;
}

/*
 * flv_list_add - Append a copy of `text` to the list.
 *
 * Reallocates the internal array if necessary and duplicates the
 * string. The initial cursor is set to 0 when the first item is added.
 */
flv_error flv_list_add(flv_list *l, const char *text)
{
	if (!l || !text) return FLV_INVALID_ARG;

	if (l->count >= l->cap)
	{
		int new_cap = l->cap ? l->cap * 2 : 32;
		char **tmp = realloc(l->items, new_cap * sizeof(char *));
		if (!tmp) return FLV_NO_MEMORY;
		l->items = tmp;
		l->cap   = new_cap;
	}

	size_t n = strlen(text) + 1;
	char *copy = malloc(n);
	if (!copy) return FLV_NO_MEMORY;
	memcpy(copy, text, n);

	l->items[l->count++] = copy;
	if (l->cursor < 0) l->cursor = 0;
	return FLV_OK;
}

/*
 * flv_list_clear - Remove all items and reset state.
 */
void flv_list_clear(flv_list *l)
{
	if (!l) return;
	for (int i = 0; i < l->count; i++) free(l->items[i]);
	l->count      = 0;
	l->cursor     = -1;
	l->selected   = -1;
	l->scroll_top = 0;
}

/*
 * flv_list_set_on_item_click - Register the activation callback.
 */
void flv_list_set_on_item_click(flv_list *l,
							  void (*cb)(flv_list *self, int index,
										 void *user),
							  void *user)
{
	if (!l) return;
	l->on_item_click      = cb;
	l->on_item_click_user = user;
}

/*
 * flv_list_get_selected_index - Return the index of the selected item.
 */
int flv_list_get_selected_index(const flv_list *l)
{
	return l ? l->selected : -1;
}

/*
 * flv_list_get_selected_text - Return the text of the selected item.
 */
const char *flv_list_get_selected_text(const flv_list *l)
{
	if (!l || l->selected < 0 || l->selected >= l->count) return NULL;
	return l->items[l->selected];
}
