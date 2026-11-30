#include "widget/text.h"
#include "core/utf8.h"
#include "event/keys.h"
#include <stdlib.h>
#include <string.h>

/*
 * text_resolve_style - Resolve the effective style for one line.
 *
 * Picks the active theme state (normal/hover/focused/disabled) and
 * applies the validity hint. The background is left as-is: if the
 * theme says TRANSPARENT, the canvas will preserve the parent's bg;
 * otherwise the widget paints the inline box of that line.
 */
static flv_style text_resolve_style(const flv_text *t)
{
	const flv_widget_state *s = flv_widget_get_state(&t->base);
	flv_style st = s->bg;
	switch (t->base.validity)
	{
		case FLV_VALID_ERROR:   st.fg = 1; break;
		case FLV_VALID_WARNING: st.fg = 3; break;
		default: break;
	}
	return st;
}

/*
 * text_line_layout - Compute the geometry of one visual line.
 *
 * Given a line [p, p+line_bytes), the available width `avail` and
 * the alignment, computes:
 *   - out_draw_cps     : codepoints to draw (before any ellipsis)
 *   - out_ellipsis      : 1 if "..." must be appended
 *   - out_line_w        : total visual width of the inline box
 *                         (draw_cps + (ellipsis ? 3 : 0))
 *   - out_start_x_off   : offset from rect.x to the inline box origin,
 *                         per the alignment (0 for LEFT, possibly
 *                         negative-avoided center/right)
 *
 * The function never produces a width larger than avail. If the
 * line is wider than avail, it clips and (optionally) truncates
 * with an ellipsis, mirroring window's draw_title().
 */
static void text_line_layout(const flv_text *t, const char *p,
							 int line_bytes, int avail,
							 int *out_draw_cps, int *out_ellipsis,
							 int *out_line_w, int *out_start_x_off)
{
	int line_cps = flv_utf8_strlen_n(p, line_bytes);
	int draw_cps      = line_cps;
	int show_ellipsis = 0;

	if (line_cps > avail)
	{
		if (t->ellipsis && avail >= 4)
		{
			draw_cps      = avail - 3;
			show_ellipsis = 1;
		}
		else
		{
			draw_cps = avail;
		}
	}

	int line_w = draw_cps + (show_ellipsis ? 3 : 0);
	int start_off = 0;
	if (t->align == FLV_TEXT_ALIGN_CENTER)
		start_off = (avail - line_w) / 2;
	else if (t->align == FLV_TEXT_ALIGN_RIGHT)
		start_off = avail - line_w;

	*out_draw_cps    = draw_cps;
	*out_ellipsis    = show_ellipsis;
	*out_line_w      = line_w;
	*out_start_x_off = start_off;
}

/*
 * text_draw - Render each line with its inline box.
 *
 * Optimization (the whole point of this function):
 *   - The outer loop stops after rect.h lines or when the buffer
 *     ends, whichever comes first.
 *   - The inner character loop stops at `draw_cps` (the actual
 *     line length after clipping). It never iterates over the
 *     empty columns to the right of a short line.
 *   - If the effective bg is not TRANSPARENT, a fill is issued
 *     only for the inline box [start_x, start_x + line_w), not
 *     for the full rect.w. Same semantics as HTML inline
 *     background.
 *   - If the effective bg is TRANSPARENT, no fill is issued at
 *     all; each character preserves the cell's existing bg.
 *
 * Cost per line is O(line_cps), not O(rect.w). A 20-wide widget
 * with three 10-char lines does 30 canvas_puts, not 60 + fills.
 */
static void text_draw(flv_widget *base, flv_canvas *c)
{
	flv_text *t = (flv_text *)base;
	flv_rect  r = base->rect;
	if (r.w <= 0 || r.h <= 0 || !t->text || !*t->text) return;

	flv_style s = text_resolve_style(t);

	const char *p = t->text;
	int line_y = 0;

	while (*p && line_y < r.h)
	{
		/* Locate end-of-line without decoding (byte scan). */
		const char *eol = p;
		while (*eol && *eol != '\n') eol++;
		int line_bytes = (int)(eol - p);

		int draw_cps, show_ellipsis, line_w, start_off;
		text_line_layout(t, p, line_bytes, r.w,
						 &draw_cps, &show_ellipsis, &line_w, &start_off);

		int start_x = r.x + start_off;
		int y       = r.y + line_y;

		/*
		 * Paint the inline box only if the user opted into a
		 * concrete bg. With TRANSPARENT, no fill is needed: the
		 * characters themselves carry the fg/attrs and the
		 * cell's existing bg is preserved by flv_canvas_put.
		 *
		 * The fill width is `line_w`, not `r.w`. This is what
		 * makes a solid-bg text behave like an HTML <span>
		 * instead of a block that eats the whole row.
		 */
		if (s.bg != FLV_COLOR_TRANSPARENT && line_w > 0)
		{
			flv_canvas_fill(c,
							flv_rect_make(start_x, y, line_w, 1),
							' ', s);
		}

		/* Draw the characters (never the trailing empty columns). */
		const char *q = p;
		for (int i = 0; i < draw_cps && q < eol; i++)
		{
			unsigned cp = flv_utf8_decode_next(&q);
			if (cp == 0) break;
			flv_canvas_put(c, start_x + i, y, cp, s);
		}

		if (show_ellipsis)
			flv_canvas_text(c, start_x + draw_cps, y, "...", s);

		/* Advance to next line. */
		if (*eol == '\n') p = eol + 1;
		else break;
		line_y++;
	}
}

/*
 * text_handle_key - Optional activation when focusable.
 *
 * The text widget is not editable, but if it is focusable and has
 * an on_click callback, Enter/Space fire it (same convention as
 * button). All other keys bubble up to the container.
 */
static int text_handle_key(flv_widget *base, int key)
{
	if (!base->enabled || !base->focused) return 0;

	if (key == FLV_KEY_ENTER || key == FLV_KEY_LINEFEED ||
		key == FLV_KEY_SPACE)
	{
		flv_widget_emit_click(base);
		return 1;
	}
	return 0;
}

/*
 * text_handle_mouse - Update hover; rely on the dispatcher for
 * the actual click callback.
 *
 * The global dispatcher (flv_widget_handle_mouse in widget.h)
 * already fires base.on_click on CLICK when the pointer is inside
 * the rect, so the widget only needs to manage `hovered`.
 */
static int text_handle_mouse(flv_widget *base, flv_mouse_event ev,
							 int x, int y)
{
	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		int old = base->hovered;
		base->hovered = flv_rect_contains(base->rect, x, y);
		return old != base->hovered;
	}
	return 0;
}

static void text_destroy(flv_widget *base)
{
	flv_text *t = (flv_text *)base;
	free(t->text);
	free(t);
}

flv_text *flv_text_new(const char *text)
{
	flv_text *t = calloc(1, sizeof(*t));
	if (!t) return NULL;

	t->base.type            = FLV_WIDGET_TYPE_TEXT;
	t->base.vt.draw         = text_draw;
	t->base.vt.handle_key   = text_handle_key;
	t->base.vt.handle_mouse = text_handle_mouse;
	t->base.vt.get_children = NULL;
	t->base.vt.destroy      = text_destroy;

	t->base.enabled  = 1;
	t->base.tab_stop = 0;   /* label by default; opt in below */

	t->align    = FLV_TEXT_ALIGN_LEFT;
	t->ellipsis = 1;

	if (text) t->text = strdup(text);

	/*
	 * Default theme:
	 *   - normal / hover / focused share the same base style
	 *     (terminal-default fg, TRANSPARENT bg, no border).
	 *   - disabled inherits normal + DIM via the helper.
	 * The user can override any state without breaking the
	 * transparency default.
	 */
	flv_style base_st = flv_style_make(FLV_COLOR_DEFAULT,
									   FLV_COLOR_TRANSPARENT, 0);
	t->base.theme.normal.border  = flv_border_none();
	t->base.theme.normal.bg      = base_st;
	t->base.theme.hover.border   = flv_border_none();
	t->base.theme.hover.bg       = base_st;
	t->base.theme.focused.border = flv_border_none();
	t->base.theme.focused.bg     = base_st;

	flv_widget_init_disabled_from_normal(&t->base);
	flv_widget_init_pressed_from_normal(&t->base);

	t->base.rect = flv_rect_make(0, 0, 0, 1);
	return t;
}

void flv_text_set_text(flv_text *t, const char *text)
{
	if (!t) return;
	free(t->text);
	t->text = text ? strdup(text) : NULL;
	flv_widget_emit_content_change(&t->base);
}

void flv_text_append_text(flv_text *t, const char *text)
{
	if (!t || !text || !*text) return;

	size_t old_len = t->text ? strlen(t->text) : 0;
	size_t add_len = strlen(text);
	size_t total   = old_len + add_len + 1;

	char *tmp = realloc(t->text, total);
	if (!tmp) return;
	memcpy(tmp + old_len, text, add_len + 1);
	t->text = tmp;

	flv_widget_emit_content_change(&t->base);
}

const char *flv_text_get_text(const flv_text *t)
{
	return t ? t->text : NULL;
}

void flv_text_set_align(flv_text *t, flv_text_align align)
{
	if (!t) return;
	t->align = align;
}

void flv_text_set_ellipsis(flv_text *t, int enable)
{
	if (!t) return;
	t->ellipsis = enable ? 1 : 0;
}

void flv_text_set_focusable(flv_text *t, int focusable)
{
	if (!t) return;
	t->base.tab_stop = focusable ? 1 : 0;
}
