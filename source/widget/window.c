#include "core/error.h"
#include "core/utf8.h"
#include "widget/window.h"

#include <stdlib.h>
#include <string.h>

/*
 * window.c - Implementation of the top-level framed container.
 *
 * A window draws a border, an optional title bar, and two control
 * buttons (maximize and close). It manages focus, mouse events
 * and clipping for its child.
 *
 * Children:
 *   The window hosts exactly one child, which must be a container
 *   (form, layout, or another window). flv_window_add_child()
 *   enforces this: a second child or a leaf widget is rejected
 *   with FLV_INVALID_ARG. The single child fills the content rect.
 *
 * The window supports two top-row layouts:
 *   - Classic (hide_top_line = 0): The top row is a border line. The
 *     title and buttons are drawn over it.
 *   - Modern (hide_top_line = 1): The top row is a solid title bar
 *     filled edge-to-edge. No border characters are drawn on this row.
 *
 * Key logic:
 *   - `draw_title`: Handles centering and left-truncation with "..."
 *     when the title does not fit.
 *   - `button_at`: Hit testing for the minimize/maximize and close
 *     buttons based on their fixed positions from the right edge.
 *   - `resolve_style` and `win_style`: Handle style inheritance
 *     (fg/bg) and the disabled (DIM) state.
 */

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

/* Forward declarations: used in flv_window_new() before its body. */
static int window_handle_mouse(flv_widget *base, flv_mouse_event ev,
							   int x, int y);
static int window_get_children(const flv_widget *self, flv_widget ***out);

/*
 * draw_text_clipped - Draw a UTF-8 string, clipping to `max_w`.
 *
 * Decodes codepoints one by one and draws them until either the
 * string ends or the maximum width is reached.
 */
static void draw_text_clipped(flv_canvas *c, int x, int y,
							  const char *s, int max_w, flv_style st)
{
	const char *p = s;
	for (int i = 0; i < max_w && *p; i++)
	{
		unsigned cp = flv_utf8_decode_next(&p);
		if (cp == 0) break;
		flv_canvas_put(c, x + i, y, cp, st);
	}
}

/*
 * local_strdup - Duplicate a string.
 *
 * Returns NULL if `s` is NULL or allocation fails.
 */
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
 * win_style - Apply DIM when the window itself is disabled.
 *
 * Used by the window's own drawing paths (background, border, title
 * bar, margins). Text and button styles go through resolve_style(),
 * which also applies DIM.
 */
static flv_style win_style(const flv_window *w, flv_style s)
{
	if (!w->base.enabled) s.attrs |= FLV_ATTR_DIM;
	return s;
}

/*
 * resolve_style - Fill in DEFAULT fg/bg from the surrounding strip.
 *
 * Inheritance rules:
 *   hide_top_line = 1 -> inherit from title_bar_style
 *   hide_top_line = 0 -> inherit from border_style
 *
 * This is the single point where inheritance happens. Every draw
 * path funnels through it, so the rules stay consistent: explicit
 * colors always win; DEFAULT inherits. The disabled state is applied
 * here too, so every text element dims uniformly.
 */
static flv_style resolve_style(const flv_window *w, flv_style s)
{
	if (w->hide_top_line)
	{
		if (s.fg == FLV_COLOR_DEFAULT) s.fg = w->title_bar_style.fg;
		if (s.bg == FLV_COLOR_DEFAULT) s.bg = w->title_bar_style.bg;
	}
	else
	{
		if (s.fg == FLV_COLOR_DEFAULT) s.fg = w->border_style.fg;
		if (s.bg == FLV_COLOR_DEFAULT) s.bg = w->border_style.bg;
	}

	if (!w->base.enabled) s.attrs |= FLV_ATTR_DIM;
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

	int total = flv_utf8_strlen(w->title);

	if (total <= area.w)
	{
		int start_x = area.x + (area.w - total) / 2;
		flv_canvas_text(c, start_x, area.y, w->title, style);
		return;
	}

	if (area.w < 4)
	{
		draw_text_clipped(c, area.x, area.y, w->title, area.w, style);
		return;
	}

	int tail_cps = area.w - 3;
	const char *tail = flv_utf8_skip_n(w->title, total - tail_cps);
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

	/*
	 * No border => no chrome row => no buttons.
	 *
	 * window_draw only calls draw_top_row() when w->border.enabled,
	 * so without a border there are no visible buttons. Returning -1
	 * here keeps button_at() consistent with what is actually drawn:
	 * a click on the (invisible) button zone must reach the child,
	 * not trigger an invisible action.
	 */
	if (!w->border.enabled) return -1;
	if (r.w < FLV_WINDOW_MIN_BUTTON_W) return -1;
	if (y != r.y) return -1;

	if (x >= r.x + r.w - 9 && x <= r.x + r.w - 7)
		return FLV_WINDOW_BTN_MAXIMIZE;
	if (x >= r.x + r.w - 5 && x <= r.x + r.w - 3)
		return FLV_WINDOW_BTN_CLOSE;

	return -1;
}

static int window_next_tab_stop(const flv_window *w, int from, int dir)
{
	int n = w->nchildren;
	if (n == 0) return -1;
	int start = (from < 0) ? (dir > 0 ? -1 : 0) : from;

	for (int step = 1; step <= n; step++)
	{
		int i = start + dir * step;
		if (i < 0) i = n - 1;
		if (i >= n) i = 0;
		flv_widget *c = w->children[i];
		if (c->tab_stop && c->enabled) return i;
	}
	return -1;
}
/* ------------------------------------------------------------------ */
/*  Border rendering                                                   */
/* ------------------------------------------------------------------ */

/*
 * draw_top_row - Render the top row (title bar or border).
 *
 * In modern mode (hide_top_line = 1), the entire row is filled with
 * the title bar style, and the title and buttons are drawn on top.
 *
 * In classic mode, border characters are drawn first, and the title
 * and buttons overwrite them.
 */
static void draw_top_row(flv_window *w, flv_canvas *c)
{
	flv_rect r = w->base.rect;
	flv_border_style b = w->border;

	if (r.w < 2) return;

	if (w->hide_top_line)
	{
		/*
		 * Modern layout: the entire row is the title bar. Fill it
		 * edge-to-edge with title_bar_style. No border characters are
		 * drawn on this row; the vertical sides start at row 1 (in
		 * draw_bottom_and_sides), so there is no discontinuity.
		 */
		flv_style bar_st = win_style(w, w->title_bar_style);
		flv_canvas_hline(c, r.x, r.y, r.w, ' ', bar_st);
	}
	else
	{
		/* Classic layout: corners and a horizontal line. */
		flv_style border_st = win_style(w, w->border_style);
		flv_canvas_put(c, r.x,           r.y, b.tl, border_st);
		flv_canvas_put(c, r.x + r.w - 1, r.y, b.tr, border_st);

		if (r.w > 2)
			flv_canvas_hline(c, r.x + 1, r.y, r.w - 2, b.h, border_st);
	}

	int has_btn = (r.w >= FLV_WINDOW_MIN_BUTTON_W);

	/* Margins match the surrounding strip so gaps are invisible. */
	flv_style margin_st = win_style(w, w->hide_top_line
		? w->title_bar_style : w->border_style);

	if (has_btn)
	{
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
	}
	else
	{
		/* Narrow: no buttons, wider title area. */
		flv_style title_st   = resolve_style(w, w->title_style);
		flv_rect  title_area = flv_rect_make(r.x + 1, r.y, r.w - 2, 1);
		draw_title(w, c, title_area, title_st);
	}
}

/*
 * draw_bottom_and_sides - Render the bottom border and vertical sides.
 */
static void draw_bottom_and_sides(flv_window *w, flv_canvas *c)
{
	flv_rect r = w->base.rect;
	flv_border_style b = w->border;
	flv_style border_st = win_style(w, w->border_style);

	if (r.h < 2) return;

	flv_canvas_put(c, r.x,           r.y + r.h - 1, b.bl, border_st);
	flv_canvas_hline(c, r.x + 1,     r.y + r.h - 1, r.w - 2, b.h, border_st);
	flv_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, b.br, border_st);

	if (r.h > 2)
	{
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2, b.v, border_st);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, b.v, border_st);
	}
}

/* ------------------------------------------------------------------ */
/*  Widget vtable                                                      */
/* ------------------------------------------------------------------ */

/*
 * window_draw - Render the window and its child.
 *
 * Draws the background, border, and title bar, then clips the canvas
 * to the window's content rect and draws its child (a container). This
 * ensures that no child widget can draw outside the window's borders.
 */
static void window_draw(flv_widget *base, flv_canvas *c)
{
	flv_window *w = (flv_window *)base;
	if (w->closed) return;

	flv_style bg = win_style(w, w->background_style);
	flv_canvas_fill(c, w->base.rect, ' ', bg);

	if (w->border.enabled && w->base.rect.w >= 2)
	{
		draw_top_row(w, c);
		draw_bottom_and_sides(w, c);
	}

	flv_rect content = flv_window_content_rect(w);
	flv_clip old_clip = flv_canvas_get_clip(c);

	/*
	 * Clip the child to the window's content rect on BOTH axes.
	 * The window does not scroll, so per-axis clipping is not
	 * needed here: the child's visible area is (by definition) the
	 * rectangle bounded by the window's chrome on all four sides.
	 * `flv_canvas_set_clip_uniform` communicates that intent
	 * directly; using the per-axis setter would also work but would
	 * suggest a distinction that does not exist.
	 *
	 * Note: any per-axis state in `old_clip.x` is preserved for
	 * future per-axis-aware parents by intersecting the X axis
	 * separately. When `old_clip` is uniform (the common case) this
	 * is a plain intersect.
	 */
	flv_clip child_clip = {
		flv_rect_intersect(old_clip.x, content),
		flv_rect_intersect(old_clip.y, content)
	};
	flv_canvas_set_clip(c, child_clip);

	if (w->nchildren > 0)
	{
		w->children[0]->rect = content;
		flv_widget_draw(w->children[0], c);
	}
	flv_canvas_set_clip(c, old_clip);
}

static void window_focus_first(flv_widget *base)
{
	flv_window *w = (flv_window *)base;
	int idx = window_next_tab_stop(w, -1, +1);
	if (idx < 0) return;
	w->focused_index = idx;
	flv_widget_set_focused(w->children[idx], 1);
}

static void window_focus_last(flv_widget *base)
{
	flv_window *w = (flv_window *)base;
	int idx = window_next_tab_stop(w, w->nchildren, -1);
	if (idx < 0) return;
	w->focused_index = idx;
	flv_widget_set_focused(w->children[idx], 1);
}

static void window_focus_clear(flv_widget *base)
{
	flv_window *w = (flv_window *)base;
	if (w->focused_index >= 0 && w->focused_index < w->nchildren) {
		flv_widget_set_focused(w->children[w->focused_index], 0);
	}
	w->focused_index = -1;
}

/*
 * window_focus_child - Focus a specific direct child of the window.
 *
 * This is the focus_child vtable hook: it is what
 * flv_widget_focus_path() calls when it needs to route focus through
 * the window on its way to a deeper descendant.
 *
 * The window currently hosts exactly one child (see the single-child
 * contract in flv_window_add_child), so the loop inside
 * flv_widget_focus_direct_child always terminates after at most one
 * iteration in practice. Using the generic helper instead of a
 * single-line assignment keeps the hook future-proof if the
 * single-child contract is ever relaxed.
 *
 * Delegates to flv_widget_focus_direct_child() for the standard
 * bookkeeping. The window has no ensure_visible() and no
 * on_focus_change; the caller handles any additional logic.
 */
static int window_focus_child(flv_widget *self, flv_widget *child)
{
	flv_window *w = (flv_window *)self;
	return flv_widget_focus_direct_child(w->children, w->nchildren,
										 &w->focused_index, child);
}
/*
 * window_handle_key - Process keyboard input.
 *
 * Gives the focused child the first chance to handle the key. If the
 * key is Tab and the child did not consume it, cycles focus among the
 * window's direct child.
 */
static int window_handle_key(flv_widget *base, int key)
{
	flv_window *w = (flv_window *)base;
	if (!base->enabled || w->closed) return 0;
	if (w->nchildren == 0) return 0;

	int r = 0;
	if (w->focused_index >= 0 && w->focused_index < w->nchildren) {
		r = flv_widget_handle_key(w->children[w->focused_index], key);
	}
	if (r) return 1;

	if (key == flv_global_keys.focus_next) {
		int next = window_next_tab_stop(w, w->focused_index, +1);
		if (next < 0) return 0;

		if (w->focused_index >= 0 && w->focused_index < w->nchildren)
			flv_widget_set_focused(w->children[w->focused_index], 0);
		w->focused_index = next;
		flv_widget_set_focused(w->children[next], 1);
		return 1;
	}

	if (key == flv_global_keys.focus_prev) {
		int prev = window_next_tab_stop(w, w->focused_index, -1);
		if (prev < 0) return 0;

		if (w->focused_index >= 0 && w->focused_index < w->nchildren)
			flv_widget_set_focused(w->children[w->focused_index], 0);
		w->focused_index = prev;
		flv_widget_set_focused(w->children[prev], 1);
		return 1;
	}
	return 0;
}

/*
 * window_destroy - Free the window and its owned resources.
 *
 * Frees the title string, the children array, and the window itself.
 * Does not destroy the children (the caller owns them).
 */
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

/*
 * flv_window_new - Allocate and initialize a new window.
 *
 * Sets up the vtable, enables the widget, and configures the default
 * theme for normal, hover, focused, and disabled states.
 */
flv_window *flv_window_new(void)
{
	flv_window *w = calloc(1, sizeof(*w));
	if (!w) return NULL;

	w->base.type            = FLV_WIDGET_TYPE_WINDOW;
	w->base.vt.draw         = window_draw;
	w->base.vt.handle_key   = window_handle_key;
	w->base.vt.handle_mouse = window_handle_mouse;
	w->base.vt.get_children = window_get_children;
	w->base.vt.focus_first  = window_focus_first;
	w->base.vt.focus_last   = window_focus_last;
	w->base.vt.focus_clear  = window_focus_clear;
	w->base.vt.focus_child  = window_focus_child;
	w->base.vt.destroy      = window_destroy;

	/* Widgets are enabled by default; calloc leaves this at 0. */
	w->base.enabled = 1;
	w->base.tab_stop = 1;

	w->border           = flv_border_single();
	w->border_style     = flv_style_default();
	w->title_style      = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
										 FLV_ATTR_BOLD);
	w->title_bar_style  = flv_style_default();
	w->background_style = flv_style_default();

	/*
	 * Default button styles: bold normal text that inherits fg/bg
	 * from the title bar, and inverted colors on hover. A_REVERSE is
	 * free in this backend (it swaps fg/bg per cell), so the hover
	 * effect costs no extra color pairs.
	 */
	flv_style btn_n = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
									 FLV_ATTR_BOLD);
	flv_style btn_h = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
									 FLV_ATTR_BOLD | FLV_ATTR_REVERSE);
	w->btn_maximize_style.normal = btn_n;
	w->btn_maximize_style.hover  = btn_h;
	w->btn_close_style.normal    = btn_n;
	w->btn_close_style.hover     = btn_h;

	/* Default disabled theme: normal theme + DIM. */
	flv_widget_init_disabled_from_normal(&w->base);
	w->base.theme.active = w->base.theme.normal;


	w->focused_index  = -1;
	w->hovered_button = -1;
	w->screen_rect    = flv_rect_make(0, 0, 0, 0);

	return w;
}

/*
 * flv_window_set_border - Configure the frame and title.
 *
 * The title string is duplicated; the caller keeps ownership of the
 * original.
 */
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

/*
 * flv_window_set_background - Set the fill style for the interior.
 */
void flv_window_set_background(flv_window *w, flv_style bg)
{
	if (!w) return;
	w->background_style = bg;
}

/*
 * flv_window_set_title_bar_style - Set the title bar background style.
 *
 * Only takes visible effect when hide_top_line = 1.
 */
void flv_window_set_title_bar_style(flv_window *w, flv_style s)
{
	if (!w) return;
	w->title_bar_style = s;
}

/*
 * flv_window_set_button_style - Set normal and hover styles for a button.
 */
void flv_window_set_button_style(flv_window *w, flv_window_button btn,
								 flv_style normal, flv_style hover)
{
	if (!w) return;
	switch (btn)
	{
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

/*
 * flv_window_set_hide_top_line - Toggle the modern title bar layout.
 */
void flv_window_set_hide_top_line(flv_window *w, int hide)
{
	if (!w) return;
	w->hide_top_line = hide ? 1 : 0;
}

/*
 * flv_window_add_child - Set the window's single child.
 *
 * The window hosts exactly one widget, which must be a container
 * (form, layout, or another window). Adding a second child, or a
 * leaf widget (button, text, textbox, list, scrollbar), returns
 * FLV_INVALID_ARG and leaves the window unmodified.
 *
 * Does not change focus. The caller must explicitly focus the
 * window (via flv_widget_set_focused) to trigger the standard
 * first-tab-stoppable-child focus propagation.
 */
flv_error flv_window_add_child(flv_window *w, flv_widget *child)
{
	if (!w || !child) return FLV_INVALID_ARG;

	/*
	 * Single-child contract: the window hosts exactly one widget,
	 * which must be a container (form, layout, or another window).
	 *
	 * Rationale:
	 *   - The window owns the title bar and control buttons, and
	 *     delegates all real layout to the child container.
	 *
	 * A container is identified by having vt.get_children set:
	 * containers expose their children for the global query API,
	 * leaves (button, text, textbox, list, scrollbar) do not.
	 */
	if (w->nchildren >= 1) return FLV_INVALID_ARG;
	if (!child->vt.get_children) return FLV_INVALID_ARG;

	if (w->nchildren >= w->cap)
	{
		int new_cap = w->cap ? w->cap * 2 : 8;
		flv_widget **tmp = realloc(w->children,
								   (size_t)new_cap * sizeof(flv_widget *));
		if (!tmp) return FLV_NO_MEMORY;
		w->children = tmp;
		w->cap      = new_cap;
	}
	w->children[w->nchildren++] = child;
	return FLV_OK;
}

/*
 * flv_window_content_rect - Return the interior rect (border subtracted).
 */
flv_rect flv_window_content_rect(const flv_window *w)
{
	if (!w) return flv_rect_make(0, 0, 0, 0);
	flv_rect r = w->base.rect;
	if (w->border.enabled) r = flv_rect_inset(r, 1);
	return r;
}

/*
 * flv_window_set_screen_rect - Set the target rect for maximize.
 */
void flv_window_set_screen_rect(flv_window *w, flv_rect screen)
{
	if (!w) return;
	w->screen_rect = screen;
}

/*
 * flv_window_set_action - Install a custom handler for a button.
 */
void flv_window_set_action(flv_window *w, flv_window_button btn,
						   flv_window_action_fn fn, void *user)
{
	if (!w) return;
	switch (btn)
	{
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

/*
 * flv_window_activate_button - Fire a button's action programmatically.
 *
 * Runs the custom handler if one is installed; otherwise applies the
 * default behavior (maximize or close).
 */
void flv_window_activate_button(flv_window *w, flv_window_button btn)
{
	if (!w || w->closed) return;

	/* Custom handler first. */
	switch (btn)
	{
		case FLV_WINDOW_BTN_MAXIMIZE:
			if (w->on_maximize)
			{
				w->on_maximize(w, w->on_maximize_user);
				return;
			}
			break;
		case FLV_WINDOW_BTN_CLOSE:
			if (w->on_close)
			{
				w->on_close(w, w->on_close_user);
				return;
			}
			break;
	}

	/* Default behavior. */
	switch (btn)
	{
		case FLV_WINDOW_BTN_MAXIMIZE:
			/* No-op if the caller has not provided the screen size. */
			if (w->screen_rect.w <= 0 || w->screen_rect.h <= 0) break;

			if (!w->maximized)
			{
				w->saved_rect = w->base.rect;
				w->base.rect  = w->screen_rect;
				w->maximized  = 1;
			}
			else
			{
				w->base.rect  = w->saved_rect;
				w->maximized  = 0;
			}
			break;

		case FLV_WINDOW_BTN_CLOSE:
			w->closed = 1;
			break;
	}
}

/*
 * window_handle_mouse - Process mouse input.
 *
 * - MOVE updates the hover state of the buttons.
 * - CLICK on a button activates it.
 * - CLICK on a child gives it focus.
 * - All other events are forwarded to its child (which should propagate
 *   it to its children).
 */
static int window_handle_mouse(flv_widget *base, flv_mouse_event ev,
							   int x, int y)
{
	flv_window *w = (flv_window *)base;
	if (!base->enabled || w->closed) return 0;

	int hit = button_at(w, x, y);

	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		int old = w->hovered_button;
		w->hovered_button = hit;
		int redraw = (old != hit);

		if (w->nchildren > 0)
		{
			if (flv_widget_handle_mouse(w->children[0], ev, x, y))
				redraw = 1;
		}
		return redraw;
	}

	if (ev == FLV_MOUSE_EVENT_CLICK && hit >= 0)
	{
		flv_window_activate_button(w, hit);
		return 1;
	}

	/*
	 * Click outside our buttons: give focus to the child under the
	 * pointer, then forward the event. This is what makes clicking
	 * a list inside a window behave as expected.
	 */
	if (ev == FLV_MOUSE_EVENT_CLICK)
	{
		for (int i = 0; i < w->nchildren; i++)
		{
			/*
			 * Do not give focus to a disabled child. The click still
			 * propagates to the child later (the loop at the bottom of
			 * this function), but the global dispatcher skips disabled
			 * widgets, so it will be a no-op for the child anyway. The
			 * point of this check is to avoid stealing focus from the
			 * currently focused sibling just because the user clicked
			 * on a disabled one.
			 */
			if (flv_rect_contains(w->children[i]->rect, x, y)
				&& w->children[i]->enabled)
			{
				if (w->focused_index != i)
				{
					if (w->focused_index >= 0 &&
						w->focused_index < w->nchildren)
						flv_widget_set_focused(w->children[w->focused_index], 0);

					w->focused_index = i;
					flv_widget_set_focused(w->children[i], 1);
				}
				break;
			}
		}
	}

	for (int i = 0; i < w->nchildren; i++)
	{
		if (flv_widget_handle_mouse(w->children[i], ev, x, y))
			return 1;
	}
	return 0;
}

/*
 * flv_window_is_maximized - Return 1 if the window is maximized.
 */
int flv_window_is_maximized(const flv_window *w)
{
	return w ? w->maximized : 0;
}

/*
 * flv_window_is_closed - Return 1 if the window is closed.
 */
int flv_window_is_closed(const flv_window *w)
{
	return w ? w->closed : 0;
}

static int window_get_children(const flv_widget *self, flv_widget ***out)
{
	const flv_window *w = (const flv_window *)self;
	if (out) *out = w->children;
	return w->nchildren;
}
