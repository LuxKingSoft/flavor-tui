#include "core/error.h"
#include "widget/list.h"
#include <stdlib.h>
#include <string.h>

/* Minimal UTF-8 decoder. Returns the codepoint at *p and advances *p. */
static unsigned utf8_next_local(const char **p)
{
	const unsigned char *s = (const unsigned char *)*p;
	if (!*s) return 0;
	unsigned cp; int extra;
	if      ((*s & 0x80) == 0x00) { cp = *s;        extra = 0; }
	else if ((*s & 0xE0) == 0xC0) { cp = *s & 0x1F; extra = 1; }
	else if ((*s & 0xF0) == 0xE0) { cp = *s & 0x0F; extra = 2; }
	else if ((*s & 0xF8) == 0xF0) { cp = *s & 0x07; extra = 3; }
	else                          { *p += 1; return 0xFFFD; }
	s++;
	for (int i = 0; i < extra; i++) {
		if ((*s & 0xC0) != 0x80) { *p += 1; return 0xFFFD; }
		cp = (cp << 6) | (*s & 0x3F);
		s++;
	}
	*p += extra + 1;
	return cp;
}

/*
 * visible_rows - Number of item rows that fit in the list.
 *
 *   The list reserves 2 rows for the scrollbar's arrow buttons:
 *   one at the top, one at the bottom. The scrollbar widget expects
 *   to occupy a full-height column with arrows at the ends.
 */
static int visible_rows(const tui_list *l)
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
static void clamp_scroll(tui_list *l)
{
	int rows = visible_rows(l);
	if (rows <= 0) { l->scroll_top = 0; return; }
	if (l->count == 0) { l->scroll_top = 0; return; }

	int max_top = l->count - rows;
	if (max_top < 0) max_top = 0;

	if (l->cursor >= 0) {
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
	tui_list *l = (tui_list *)user;
	l->scroll_top = new_offset;
	int rows = visible_rows(l);
	if (l->cursor < l->scroll_top) l->cursor = l->scroll_top;
	if (l->cursor >= l->scroll_top + rows) l->cursor = l->scroll_top + rows - 1;
	if (l->cursor >= l->count) l->cursor = l->count - 1;
}

static void list_draw(tui_widget *base, tui_canvas *c)
{
	tui_list *l = (tui_list *)base;
	tui_rect  r = l->base.rect;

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
	int text_w  = has_bar ? r.w - 1 : r.w;
	int rows    = r.h - 2;

	for (int i = 0; i < rows; i++) {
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
		tui_style s = l->item_style;
		if (idx == l->selected) s = l->selected_style;
		if (idx == l->cursor)   s = l->cursor_style;

		tui_canvas_fill(c, tui_rect_make(r.x, r.y + 1 + i, text_w, 1),
						' ', s);

		const char *p = l->items[idx];
		int col = 0;
		while (*p && col < text_w) {
			unsigned cp = utf8_next_local(&p);
			if (cp == 0) break;
			tui_canvas_put(c, r.x + col, r.y + 1 + i, cp, s);
			col++;
		}
	}

	/*
	 * Draw the scrollbar if needed.
	 *   We set its rect and state before drawing so it knows what
	 *   thumb size and position to use.
	 */
	if (has_bar) {
		l->scrollbar->base.rect = tui_rect_make(r.x + r.w - 1, r.y, 1, r.h);
		tui_scrollbar_set_state(l->scrollbar, l->count, rows, l->scroll_top);
		tui_widget_draw((tui_widget *)l->scrollbar, c);
	}
}

static int list_handle_key(tui_widget *base, int key)
{
	tui_list *l = (tui_list *)base;

	/* Ignore keys unless focused. Focus is managed by the container. */
	if (!l->base.focused || l->count == 0) return 0;

	int rows = visible_rows(l);
	if (rows <= 0) rows = 1;

	/* Any keyboard navigation cancels scrollbar hover. */
	l->scrollbar_hover = 0;

	switch (key) {
		case 0403: case 'k':   /* Up */
			if (l->cursor > 0) l->cursor--;
			clamp_scroll(l); return 1;
		case 0402: case 'j':   /* Down */
			if (l->cursor + 1 < l->count) l->cursor++;
			clamp_scroll(l); return 1;
		case 0523:             /* Page Up */
			l->cursor -= rows; if (l->cursor < 0) l->cursor = 0;
			clamp_scroll(l); return 1;
		case 0522:             /* Page Down */
			l->cursor += rows; if (l->cursor >= l->count) l->cursor = l->count - 1;
			clamp_scroll(l); return 1;
		case 0406:             /* Home */
			l->cursor = 0; clamp_scroll(l); return 1;
		case 0550:             /* End */
			l->cursor = l->count - 1; clamp_scroll(l); return 1;
		case '\n': case '\r':
			/* Enter commits the cursor position as the new selection. */
			if (l->cursor >= 0) {
				l->selected = l->cursor;
				if (l->on_activate)
					l->on_activate(l, l->selected, l->on_activate_user);
			}
			return 1;
	}
	return 0;
}

static int list_handle_mouse(tui_widget *base, tui_mouse_event ev,
							 int x, int y)
{
	tui_list *l = (tui_list *)base;

	/*
	 * Scrollbar priority:
	 *   The scrollbar gets first crack at the event. It may be in
	 *   the middle of a drag and needs to see events even when they
	 *   fall outside its rect.
	 */
	if (l->count > (l->base.rect.h - 2)) {
		if (tui_widget_handle_mouse((tui_widget *)l->scrollbar, ev, x, y))
			return 1;
	}

	if (!tui_rect_contains(l->base.rect, x, y)) return 0;

	int r_w = l->base.rect.w;
	int r_h = l->base.rect.h;
	int is_scrollbar = (x == l->base.rect.x + r_w - 1) &&
	(l->count > r_h - 2);

	if (ev == TUI_MOUSE_EVENT_MOVE) {
		int redraw = 0;
		if (is_scrollbar) {
			int old = l->scrollbar_hover;
			if (y == l->base.rect.y)               l->scrollbar_hover = 1;
			else if (y == l->base.rect.y + r_h - 1) l->scrollbar_hover = 2;
			else                                    l->scrollbar_hover = 3;
			if (old != l->scrollbar_hover) redraw = 1;
		} else {
			int row = y - l->base.rect.y - 1;
			int idx = l->scroll_top + row;
			if (idx >= 0 && idx < l->count) {
				if (l->cursor != idx) { l->cursor = idx; redraw = 1; }
			}
			if (l->scrollbar_hover != 0) {
				l->scrollbar_hover = 0;
				redraw = 1;
			}
		}
		return redraw;
	}

	if (ev == TUI_MOUSE_EVENT_CLICK) {
		if (is_scrollbar) {
			/*
			 * Legacy fallback for scrollbars that predate the
			 * standalone widget. Modern lists route through the
			 * scrollbar first, so this path is only hit when the
			 * scrollbar itself declines (e.g., click on empty
			 * space past the thumb).
			 */
			if (y == l->base.rect.y) {
				if (l->scroll_top > 0) l->scroll_top--;
				return 1;
			} else if (y == l->base.rect.y + r_h - 1) {
				int max_top = l->count - (r_h - 2);
				if (l->scroll_top < max_top) l->scroll_top++;
				return 1;
			}
			return 0;
		}

		int row = y - l->base.rect.y - 1;
		int idx = l->scroll_top + row;
		if (idx >= 0 && idx < l->count) {
			l->cursor   = idx;
			l->selected = idx;
			if (l->on_activate)
				l->on_activate(l, l->selected, l->on_activate_user);
			return 1;
		}
	}
	return 0;
}

static void list_destroy(tui_widget *base)
{
	tui_list *l = (tui_list *)base;
	tui_widget_destroy((tui_widget *)l->scrollbar);
	tui_list_clear(l);
	free(l->items);
	free(l);
}

tui_list *tui_list_new(void)
{
	tui_list *l = calloc(1, sizeof(*l));
	if (!l) return NULL;

	l->base.vt.draw         = list_draw;
	l->base.vt.handle_key   = list_handle_key;
	l->base.vt.handle_mouse = list_handle_mouse;
	l->base.vt.destroy      = list_destroy;

	l->cursor         = -1;
	l->selected       = -1;
	l->scrollbar_hover = 0;
	l->scrollbar = tui_scrollbar_new(TUI_SCROLLBAR_VERTICAL,
									 on_scrollbar_change, l);

	l->item_style     = tui_style_default();
	l->cursor_style   = tui_style_make(TUI_COLOR_DEFAULT, 4, TUI_ATTR_BOLD);
	l->selected_style = tui_style_make(TUI_COLOR_DEFAULT, 2, TUI_ATTR_BOLD);

	l->scrollbar_track_style = tui_style_make(TUI_COLOR_DEFAULT,
											  TUI_COLOR_DEFAULT,
										   TUI_ATTR_DIM);
	l->scrollbar_thumb_style = tui_style_make(TUI_COLOR_DEFAULT,
											  TUI_COLOR_DEFAULT,
										   TUI_ATTR_BOLD);
	l->scrollbar_btn_style   = tui_style_default();
	l->scrollbar_btn_hover_style = tui_style_make(TUI_COLOR_DEFAULT,
												  TUI_COLOR_DEFAULT,
											   TUI_ATTR_BOLD | TUI_ATTR_REVERSE);

	return l;
}

flavor_error tui_list_add(tui_list *l, const char *text)
{
	if (!l || !text) return FLV_INVALID_ARG;

	if (l->count >= l->cap) {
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

void tui_list_clear(tui_list *l)
{
	if (!l) return;
	for (int i = 0; i < l->count; i++) free(l->items[i]);
	l->count      = 0;
	l->cursor     = -1;
	l->selected   = -1;
	l->scroll_top = 0;
}

void tui_list_set_on_activate(tui_list *l,
							  void (*cb)(tui_list *self, int index,
										 void *user),
							  void *user)
{
	if (!l) return;
	l->on_activate      = cb;
	l->on_activate_user = user;
}

int tui_list_get_selected_index(const tui_list *l)
{
	return l ? l->selected : -1;
}

const char *tui_list_get_selected_text(const tui_list *l)
{
	if (!l || l->selected < 0 || l->selected >= l->count) return NULL;
	return l->items[l->selected];
}
