#include "widget/button.h"
#include "core/utf8.h"       /* For flv_utf8_strlen */
#include <stdlib.h>
#include <string.h>

static void button_draw(flv_widget *base, flv_canvas *c)
{
	flv_button *b = (flv_button *)base;
	flv_rect r = b->base.rect;
	flv_widget_state *state = flv_widget_get_state(base);

	/* Pressed state overrides the theme's background */
	flv_style s = state->bg;
	if (b->is_pressing) s = b->style_pressed;

	/* Fill the background */
	flv_canvas_fill(c, r, ' ', s);

	/* Draw the border using the current theme state */
	if (state->border.enabled && r.w > 2 && r.h > 2) {
		flv_canvas_put(c, r.x,           r.y,           state->border.tl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y,           state->border.tr, state->border_color);
		flv_canvas_put(c, r.x,           r.y + r.h - 1, state->border.bl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, state->border.br, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y,           r.w - 2, state->border.h, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y + r.h - 1, r.w - 2, state->border.h, state->border_color);
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2, state->border.v, state->border_color);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, state->border.v, state->border_color);
	}

	/* Center the label (using utf8 length for multibyte characters) */
	int len = flv_utf8_strlen(b->label);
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

static int button_handle_mouse(flv_widget *base, flv_mouse_event ev, int x, int y)
{
	flv_button *b = (flv_button *)base;
	int inside = flv_rect_contains(b->base.rect, x, y);

	if (ev == FLV_MOUSE_EVENT_MOVE) {
		int old = base->hovered;
		base->hovered = inside;
		return old != inside;
	}

	if (ev == FLV_MOUSE_EVENT_PRESS && inside) {
		b->is_pressing = 1;
		return 1;
	}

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

flv_button *flv_button_new(const char *label, flv_button_cb cb, void *user)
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
	b->base.theme.normal.border  = flv_border_single();
	b->base.theme.normal.bg      = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);
	b->base.theme.normal.border_color = flv_style_default();

	b->base.theme.hover.border   = flv_border_single();
	b->base.theme.hover.bg       = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	b->base.theme.hover.border_color = flv_style_default();

	b->base.theme.focused.border = flv_border_double();
	b->base.theme.focused.bg     = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	b->base.theme.focused.border_color = flv_style_default();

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
