#include "core/error.h"
#include "widget/window.h"

#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/*  Layout constants                                                   */
/* ------------------------------------------------------------------ */

/*
 * Minimum width to show the control buttons.
 *
 * Why 15:
 *   +-------------+-----------------------------+
 *   | title (4)   | margin(1) max(3) margin(1) close(3) corner(1) |
 *   +-------------+-----------------------------+
 *
 *   The title needs at least 4 cells to be readable.
 *   The buttons + margins + corners take 11 cells.
 *   4 + 11 = 15.
 */
#define FLV_WINDOW_MIN_BUTTON_W 15

#define GLYPH_MAXIMIZE      0x25A1   /* □ */
#define GLYPH_RESTORE       0x25A3   /* ▣ */
#define GLYPH_CLOSE         0x2715   /* ✕ */

/* Forward declaration: used in flv_window_new() before its body. */
static int window_handle_mouse(flv_widget *base, flv_mouse_event ev,
							   int x, int y);

/* ------------------------------------------------------------------ */
/*  UTF-8 helpers                                                      */
/* ------------------------------------------------------------------ */

static unsigned utf8_next(const char **p)
{
	const unsigned char *s = (const unsigned char *)*p;
	if (!*s) return 0;

	unsigned cp;
	int      extra;

	if      ((*s & 0x80) == 0x00) { cp =  *s;        extra = 0; }
	else if ((*s & 0xE0) == 0xC0) { cp =  *s & 0x1F; extra = 1; }
	else if ((*s & 0xF0) == 0xE0) { cp =  *s & 0x0F; extra = 2; }
	else if ((*s & 0xF8) == 0xF0) { cp =  *s & 0x07; extra = 3; }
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

static const char *utf8_skip_n(const char *s, int n)
{
	const char *p = s;
	for (int i = 0; i < n && *p; i++)
		utf8_next(&p);
	return p;
}

static int utf8_count(const char *s)
{
	int n = 0;
	const char *p = s;
	while (*p) { utf8_next(&p); n++; }
	return n;
}

static void draw_text_clipped(flv_canvas *c, int x, int y,
							  const char *s, int max_w, flv_style st)
{
	const char *p = s;
	for (int i = 0; i < max_w && *p; i++) {
		unsigned cp = utf8_next(&p);
		if (cp == 0) break;
		flv_canvas_put(c, x + i, y, cp, st);
	}
}

static char *local_strdup(const char *s)
{
	if (!s) return NULL;
	size_t n = strlen(s) + 1;
	char *p = malloc(n);
	if (!p) return NULL;
	memcpy(p, s, n);
	return p;
}

/* ------------------------------------------------------------------ */
/*  Style resolution                                                   */
/* ------------------------------------------------------------------ */

/*
 * resolve_style - Fill in DEFAULT fg/bg from the surrounding strip.
 *
 * Inheritance rules:
 *   hide_top_line = 1 -> inherit from title_bar_style
 *   hide_top_line = 0 -> inherit from border_style
 *
 * This is the single point where inheritance happens. Every draw
 * path funnels through it, so the rules stay consistent: explicit
 * colors always win; DEFAULT inherits.
 */
static flv_style resolve_style(const flv_window *w, flv_style s)
{
	if (w->hide_top_line) {
		if (s.fg == FLV_COLOR_DEFAULT) s.fg = w->title_bar_style.fg;
		if (s.bg == FLV_COLOR_DEFAULT) s.bg = w->title_bar_style.bg;
	} else {
		if (s.fg == FLV_COLOR_DEFAULT) s.fg = w->border_style.fg;
		if (s.bg == FLV_COLOR_DEFAULT) s.bg = w->border_style.bg;
	}
	return s;
}

/* ------------------------------------------------------------------ */
/*  Title rendering                                                    */
/* ------------------------------------------------------------------ */

/*
 * draw_title - Render the title in `area`, truncating from the left
 *              with "..." when it does not fit.
 *
 * Truncation logic:
 *
 *   Title: "A very long window title"
 *
 *   Case 1: fits
 *     +--------------------------------+
 *     |      A very long window title  |
 *     +--------------------------------+
 *
 *   Case 2: does not fit, area.w >= 4
 *     +--------------------------------+
 *     |           ...window title      |
 *     +--------------------------------+
 *
 *   Case 3: does not fit, area.w < 4
 *     +--------------------------------+
 *     |           ...                  |
 *     +--------------------------------+
 *     (No room for "..." + text, so we clip from the start.)
 *
 * Why truncate from the left:
 *   The end of a filename or path is usually the most meaningful
 *   part. Browsers and file managers do the same.
 */
static void draw_title(flv_window *w, flv_canvas *c, flv_rect area,
					   flv_style style)
{
	if (!w->title || !*w->title || area.w < 1) return;

	int total = utf8_count(w->title);

	if (total <= area.w) {
		int start_x = area.x + (area.w - total) / 2;
		flv_canvas_text(c, start_x, area.y, w->title, style);
		return;
	}

	if (area.w < 4) {
		draw_text_clipped(c, area.x, area.y, w->title, area.w, style);
		return;
	}

	int tail_cps = area.w - 3;
	const char *tail = utf8_skip_n(w->title, total - tail_cps);
	flv_canvas_text(c, area.x, area.y, "...", style);
	flv_canvas_text(c, area.x + 3, area.y, tail, style);
}

/* ------------------------------------------------------------------ */
/*  Hit testing                                                        */
/* ------------------------------------------------------------------ */

/*
 * button_at - Return the button under (x, y) or -1.
 *
 * Button positions:
 *
 *   The buttons are laid out from the right edge:
 *
 *     col w-1: corner
 *     col w-2: margin
 *     col w-3: close button (pad)
 *     col w-4: close button (glyph)
 *     col w-5: close button (pad)
 *     col w-6: margin
 *     col w-7: maximize button (pad)
 *     col w-8: maximize button (glyph)
 *     col w-9: maximize button (pad)
 *     col w-10: margin
 *
 *   This is why the hit test checks:
 *     x >= r.x + r.w - 9 && x <= r.x + r.w - 7  (maximize)
 *     x >= r.x + r.w - 5 && x <= r.x + r.w - 3  (close)
 */
static int button_at(const flv_window *w, int x, int y)
{
	flv_rect r = w->base.rect;
	if (r.w < FLV_WINDOW_MIN_BUTTON_W) return -1;
	if (y != r.y) return -1;

	if (x >= r.x + r.w - 9 && x <= r.x + r.w - 7)
		return FLV_WINDOW_BTN_MAXIMIZE;

	if (x >= r.x + r.w - 5 && x <= r.x + r.w - 3)
		return FLV_WINDOW_BTN_CLOSE;

	return -1;
}

/* ------------------------------------------------------------------ */
/*  Border rendering                                                   */
/* ------------------------------------------------------------------ */

static void draw_top_row(flv_window *w, flv_canvas *c)
{
	flv_rect r = w->base.rect;
	flv_border_style b = w->border;

	if (r.w < 2) return;

	if (w->hide_top_line) {
		/*
		 * Modern layout: the entire row is the title bar. Fill it
		 * edge-to-edge with title_bar_style. No border characters are
		 * drawn on this row; the vertical sides start at row 1 (in
		 * draw_bottom_and_sides), so there is no discontinuity.
		 */
		flv_canvas_hline(c, r.x, r.y, r.w, ' ', w->title_bar_style);
	} else {
		/* Classic layout: corners and a horizontal line. */
		flv_canvas_put(c, r.x,           r.y, b.tl, w->border_style);
		flv_canvas_put(c, r.x + r.w - 1, r.y, b.tr, w->border_style);
		if (r.w > 2)
			flv_canvas_hline(c, r.x + 1, r.y, r.w - 2, b.h,
							 w->border_style);
	}

	int has_btn = (r.w >= FLV_WINDOW_MIN_BUTTON_W);

	/* Margins match the surrounding strip so gaps are invisible. */
	flv_style margin_st = w->hide_top_line ? w->title_bar_style
	: w->border_style;

	if (has_btn) {
		int hover_max   = (w->hovered_button == FLV_WINDOW_BTN_MAXIMIZE);
		int hover_close = (w->hovered_button == FLV_WINDOW_BTN_CLOSE);

		flv_style max_st = resolve_style(w,
										 hover_max ? w->btn_maximize_style.hover
										 : w->btn_maximize_style.normal);
		flv_style close_st = resolve_style(w,
										   hover_close ? w->btn_close_style.hover
										   : w->btn_close_style.normal);

		/* Margin between the title area and the first button. */
		flv_canvas_put(c, r.x + r.w - 10, r.y, ' ', margin_st);

		/* Maximize button: pad, glyph, pad. */
		flv_canvas_put(c, r.x + r.w - 9, r.y, ' ', max_st);
		unsigned max_cp = w->maximized ? GLYPH_RESTORE : GLYPH_MAXIMIZE;
		flv_canvas_put(c, r.x + r.w - 8, r.y, max_cp, max_st);
		flv_canvas_put(c, r.x + r.w - 7, r.y, ' ', max_st);

		/* Margin between the two buttons. */
		flv_canvas_put(c, r.x + r.w - 6, r.y, ' ', margin_st);

		/* Close button: pad, glyph, pad. */
		flv_canvas_put(c, r.x + r.w - 5, r.y, ' ', close_st);
		flv_canvas_put(c, r.x + r.w - 4, r.y, GLYPH_CLOSE, close_st);
		flv_canvas_put(c, r.x + r.w - 3, r.y, ' ', close_st);

		/* Margin before the top-right corner. */
		flv_canvas_put(c, r.x + r.w - 2, r.y, ' ', margin_st);

		/*
		 * Title area: cols 1..w-11.
		 *   The title must not overlap the margins or the buttons.
		 *   The width is w - 11 because:
		 *     - 1 cell for the left corner
		 *     - 10 cells for the right side (margin + max + margin +
		 *       close + margin + corner)
		 */
		flv_style title_st   = resolve_style(w, w->title_style);
		flv_rect  title_area = flv_rect_make(r.x + 1, r.y, r.w - 11, 1);
		draw_title(w, c, title_area, title_st);
	} else {
		/* Narrow: no buttons, wider title area. */
		flv_style title_st   = resolve_style(w, w->title_style);
		flv_rect  title_area = flv_rect_make(r.x + 1, r.y, r.w - 2, 1);
		draw_title(w, c, title_area, title_st);
	}
}

static void draw_bottom_and_sides(flv_window *w, flv_canvas *c)
{
	flv_rect r = w->base.rect;
	flv_border_style b = w->border;

	if (r.h < 2) return;

	flv_canvas_put(c, r.x,           r.y + r.h - 1, b.bl, w->border_style);
	flv_canvas_hline(c, r.x + 1,     r.y + r.h - 1, r.w - 2, b.h,
					 w->border_style);
	flv_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, b.br, w->border_style);

	if (r.h > 2) {
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2, b.v,
						 w->border_style);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, b.v,
						 w->border_style);
	}
}

/* ------------------------------------------------------------------ */
/*  Widget vtable                                                      */
/* ------------------------------------------------------------------ */

static void window_draw(flv_widget *base, flv_canvas *c)
{
	flv_window *w = (flv_window *)base;
	if (w->closed) return;

	flv_canvas_fill(c, w->base.rect, ' ', w->background_style);

	if (w->border.enabled && w->base.rect.w >= 2) {
		draw_top_row(w, c);
		draw_bottom_and_sides(w, c);
	}

	/*
	 * Give every child the full content rect. Widgets that manage
	 * their own layout (layout, form) will subdivide it further; a
	 * bare child simply fills the whole interior.
	 */
	flv_rect content = flv_window_content_rect(w);
	for (int i = 0; i < w->nchildren; i++) {
		w->children[i]->rect = content;
		flv_widget_draw(w->children[i], c);
	}
}

static int window_handle_key(flv_widget *base, int key)
{
	flv_window *w = (flv_window *)base;
	if (w->closed) return 0;

	/* Give the focused child first crack at the key. */
	if (w->focused_index >= 0 && w->focused_index < w->nchildren) {
		if (flv_widget_handle_key(w->children[w->focused_index], key))
			return 1;
	}

	/*
	 * If the child did not consume it and this is Tab, cycle focus
	 * among direct children. Useful when the window has multiple
	 * children and no container is managing focus.
	 */
	if (key == '\t') {
		if (w->nchildren > 1) {
			w->children[w->focused_index]->focused = 0;
			w->focused_index = (w->focused_index + 1) % w->nchildren;
			w->children[w->focused_index]->focused = 1;
			return 1;
		}
	}
	return 0;
}

static void window_destroy(flv_widget *base)
{
	flv_window *w = (flv_window *)base;
	free(w->title);
	free(w->children);
	free(w);
}

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

flv_window *flv_window_new(void)
{
	flv_window *w = calloc(1, sizeof(*w));
	if (!w) return NULL;

	w->base.vt.draw         = window_draw;
	w->base.vt.handle_key   = window_handle_key;
	w->base.vt.handle_mouse = window_handle_mouse;
	w->base.vt.destroy      = window_destroy;

	w->border           = flv_border_single();
	w->border_style     = flv_style_default();
	w->title_style      = flv_style_make(FLV_COLOR_DEFAULT,
										 FLV_COLOR_DEFAULT,
										 FLV_ATTR_BOLD);
	w->title_bar_style  = flv_style_default();
	w->background_style = flv_style_default();

	/*
	 * Default button styles: bold normal text that inherits fg/bg
	 * from the title bar, and inverted colors on hover. A_REVERSE is
	 * free in this backend (it swaps fg/bg per cell), so the hover
	 * effect costs no extra color pairs.
	 */
	flv_style btn_n = flv_style_make(FLV_COLOR_DEFAULT,
									 FLV_COLOR_DEFAULT,
								  FLV_ATTR_BOLD);
	flv_style btn_h = flv_style_make(FLV_COLOR_DEFAULT,
									 FLV_COLOR_DEFAULT,
								  FLV_ATTR_BOLD | FLV_ATTR_REVERSE);
	w->btn_maximize_style.normal = btn_n;
	w->btn_maximize_style.hover  = btn_h;
	w->btn_close_style.normal    = btn_n;
	w->btn_close_style.hover     = btn_h;

	w->focused_index  = -1;
	w->hovered_button = -1;
	w->screen_rect    = flv_rect_make(0, 0, 0, 0);

	return w;
}

void flv_window_set_border(flv_window *w,
						   flv_border_style style,
						   flv_style border_color,
						   const char *title)
{
	if (!w) return;
	w->border       = style;
	w->border_style = border_color;
	free(w->title);
	w->title = local_strdup(title);
}

void flv_window_set_background(flv_window *w, flv_style bg)
{
	if (!w) return;
	w->background_style = bg;
}

void flv_window_set_title_bar_style(flv_window *w, flv_style s)
{
	if (!w) return;
	w->title_bar_style = s;
}

void flv_window_set_button_style(flv_window *w, flv_window_button btn,
								 flv_style normal, flv_style hover)
{
	if (!w) return;
	switch (btn) {
		case FLV_WINDOW_BTN_MAXIMIZE:
			w->btn_maximize_style.normal = normal;
			w->btn_maximize_style.hover  = hover;
			break;
		case FLV_WINDOW_BTN_CLOSE:
			w->btn_close_style.normal = normal;
			w->btn_close_style.hover  = hover;
			break;
	}
}

void flv_window_set_hide_top_line(flv_window *w, int hide)
{
	if (!w) return;
	w->hide_top_line = hide ? 1 : 0;
}

flv_error flv_window_add_child(flv_window *w, flv_widget *child)
{
	if (!w || !child) return FLV_INVALID_ARG;

	if (w->nchildren >= w->cap) {
		int new_cap = w->cap ? w->cap * 2 : 8;
		flv_widget **tmp = realloc(w->children,
								   new_cap * sizeof(flv_widget *));
		if (!tmp) return FLV_NO_MEMORY;
		w->children = tmp;
		w->cap      = new_cap;
	}
	w->children[w->nchildren++] = child;
	return FLV_OK;
}

flv_rect flv_window_content_rect(const flv_window *w)
{
	if (!w) return flv_rect_make(0, 0, 0, 0);
	flv_rect r = w->base.rect;
	if (w->border.enabled) r = flv_rect_inset(r, 1);
	return r;
}

void flv_window_set_screen_rect(flv_window *w, flv_rect screen)
{
	if (!w) return;
	w->screen_rect = screen;
}

void flv_window_set_action(flv_window *w, flv_window_button btn,
						   flv_window_action_fn fn, void *user)
{
	if (!w) return;
	switch (btn) {
		case FLV_WINDOW_BTN_MAXIMIZE:
			w->on_maximize      = fn;
			w->on_maximize_user = user;
			break;
		case FLV_WINDOW_BTN_CLOSE:
			w->on_close         = fn;
			w->on_close_user    = user;
			break;
	}
}

void flv_window_activate_button(flv_window *w, flv_window_button btn)
{
	if (!w || w->closed) return;

	/* Custom handler first. */
	switch (btn) {
		case FLV_WINDOW_BTN_MAXIMIZE:
			if (w->on_maximize) { w->on_maximize(w, w->on_maximize_user); return; }
			break;
		case FLV_WINDOW_BTN_CLOSE:
			if (w->on_close) { w->on_close(w, w->on_close_user); return; }
			break;
	}

	/* Default behavior. */
	switch (btn) {
		case FLV_WINDOW_BTN_MAXIMIZE:
			/* No-op if the caller has not provided the screen size. */
			if (w->screen_rect.w <= 0 || w->screen_rect.h <= 0) break;
			if (!w->maximized) {
				w->saved_rect = w->base.rect;
				w->base.rect  = w->screen_rect;
				w->maximized  = 1;
			} else {
				w->base.rect  = w->saved_rect;
				w->maximized  = 0;
			}
			break;

		case FLV_WINDOW_BTN_CLOSE:
			w->closed = 1;
			break;
	}
}

static int window_handle_mouse(flv_widget *base, flv_mouse_event ev,
							   int x, int y)
{
	flv_window *w = (flv_window *)base;
	if (w->closed) return 0;

	int hit = button_at(w, x, y);

	if (ev == FLV_MOUSE_EVENT_MOVE) {
		int old = w->hovered_button;
		w->hovered_button = hit;
		int redraw = (old != hit);

		for (int i = 0; i < w->nchildren; i++) {
			if (flv_widget_handle_mouse(w->children[i], ev, x, y))
				redraw = 1;
		}
		return redraw;
	}

	if (ev == FLV_MOUSE_EVENT_CLICK && hit >= 0) {
		flv_window_activate_button(w, hit);
		return 1;
	}

	/*
	 * Click outside our buttons: give focus to the child under the
	 * pointer, then forward the event. This is what makes clicking
	 * a list inside a window behave as expected.
	 */
	if (ev == FLV_MOUSE_EVENT_CLICK) {
		for (int i = 0; i < w->nchildren; i++) {
			if (flv_rect_contains(w->children[i]->rect, x, y)) {
				if (w->focused_index != i) {
					if (w->focused_index >= 0 &&
						w->focused_index < w->nchildren)
						w->children[w->focused_index]->focused = 0;
					w->focused_index = i;
					w->children[i]->focused = 1;
				}
				break;
			}
		}
	}

	for (int i = 0; i < w->nchildren; i++) {
		if (flv_widget_handle_mouse(w->children[i], ev, x, y))
			return 1;
	}
	return 0;
}

int flv_window_is_maximized(const flv_window *w)
{
	return w ? w->maximized : 0;
}

int flv_window_is_closed(const flv_window *w)
{
	return w ? w->closed : 0;
}
