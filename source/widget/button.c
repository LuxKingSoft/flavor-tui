#include "widget/button.h"
#include <stdlib.h>
#include <string.h>

static void button_draw(flv_widget *base, flv_canvas *c)
{
	flv_button *b = (flv_button *)base;
	flv_rect r = b->base.rect;
	flv_widget_state *state = flv_widget_get_state(base);

	/* Pressed is button-specific, overrides normal theme */
	flv_style s = state->bg;
	flv_border_style bs = state->border;
	flv_style bcs = state->border_color;
	if (b->is_pressing)      s = b->style_pressed;

	/* Fill the background with the chosen style. */
	flv_canvas_fill(c, r, ' ', s);

	/* Draw the border, if enabled. */
	if (b->border.enabled && r.w > 2 && r.h > 2) {
		flv_canvas_put(c, r.x,           r.y,           b->border.tl, b->border_style);
		flv_canvas_put(c, r.x + r.w - 1, r.y,           b->border.tr, b->border_style);
		flv_canvas_put(c, r.x,           r.y + r.h - 1, b->border.bl, b->border_style);
		flv_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, b->border.br, b->border_style);
		flv_canvas_hline(c, r.x + 1, r.y,           r.w - 2, b->border.h, b->border_style);
		flv_canvas_hline(c, r.x + 1, r.y + r.h - 1, r.w - 2, b->border.h, b->border_style);
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2, b->border.v, b->border_style);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, b->border.v, b->border_style);
	}

	/*
	 * Center the label.
	 *
	 * If the label is wider than the button, the canvas clipping will
	 * cut it off. A future improvement could be to elide with "..."
	 * the way the window title does.
	 */
	int len = (int)strlen(b->label);
	int tx  = r.x + (r.w - len) / 2;
	int ty  = r.y + (r.h / 2);
	flv_canvas_text(c, tx, ty, b->label, s);
}

static int button_handle_key(flv_widget *base, int key)
{
	flv_button *b = (flv_button *)base;
	if (!b->base.focused) return 0;

	/* Enter, Space, or Carriage Return trigger the click. */
	if (key == '\n' || key == '\r' || key == ' ') {
		if (b->on_click) b->on_click(b->on_click_user);
		return 1;
	}
	return 0;
}

static int button_handle_mouse(flv_widget *base, flv_mouse_event ev,
							   int x, int y)
{
	flv_button *b = (flv_button *)base;
	int inside = flv_rect_contains(b->base.rect, x, y);

	/*
	 * Hover logic:
	 *   We update `focused` on MOVE so the button looks highlighted
	 *   when the mouse is over it. This is a common UI pattern.
	 */
	if (ev == FLV_MOUSE_EVENT_MOVE) {
		int old = base->hovered;
		base->hovered = inside;
		return old != inside;
	}

	/*
	 * Press logic:
	 *   If the user presses inside, we set the pressed state. The
	 *   actual click (on_click callback) is NOT fired yet.
	 */
	if (ev == FLV_MOUSE_EVENT_PRESS && inside) {
		b->is_pressing = 1;
		return 1;
	}

	/*
	 * Release logic:
	 *   The click only fires if the release happens inside the
	 *   button. If the user drags off the button before releasing,
	 *   it cancels the click. This matches native desktop behavior.
	 */
	if (ev == FLV_MOUSE_EVENT_RELEASE) {
		if (b->is_pressing && inside && b->on_click)
			b->on_click(b->on_click_user);
		b->is_pressing = 0;
		return 1;
	}

	return 0;
}

static void button_destroy(flv_widget *base)
{
	flv_button *b = (flv_button *)base;
	free(b->label);
	free(b);
}

flv_button *flv_button_new(const char *label, flv_button_cb cb,
						   void *user)
{
	flv_button *b = calloc(1, sizeof(*b));
	if (!b) return NULL;

	b->base.vt.draw         = button_draw;
	b->base.vt.handle_key   = button_handle_key;
	b->base.vt.handle_mouse = button_handle_mouse;
	b->base.vt.destroy      = button_destroy;

	b->label         = strdup(label);
	b->on_click      = cb;
	b->on_click_user = user;

	/* Default theme */
	b->base.theme.normal.border = flv_border_single();
	b->base.theme.normal.bg     = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	b->base.theme.hover.border  = flv_border_single();
	b->base.theme.hover.bg      = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);

	b->base.theme.focused.border = flv_border_double();
	b->base.theme.focused.bg     = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);

	b->style_pressed = flv_style_make(0, 7, FLV_ATTR_BOLD);

	/* Default size: wide enough for "OK", tall enough for a frame. */
	b->base.rect = flv_rect_make(0, 0, 15, 3);
	return b;
}

void flv_button_set_size(flv_button *b, int w, int h)
{
	if (!b) return;
	b->base.rect.w = w;
	b->base.rect.h = h;
}

/*void flv_button_set_styles(flv_button *b, flv_style normal,
						   flv_style hover, flv_style pressed)
{
	if (!b) return;
	b->style_normal  = normal;
	b->style_hover   = hover;
	b->style_pressed = pressed;
}*/

/*void flv_button_set_border(flv_button *b, flv_border_style border,
						   flv_style border_style)
{
	if (!b) return;
	b->border       = border;
	b->border_style = border_style;
}*/
