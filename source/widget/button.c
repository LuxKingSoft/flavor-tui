#include "widget/button.h"
#include <stdlib.h>
#include <string.h>

static void button_draw(tui_widget *base, tui_canvas *c)
{
	tui_button *b = (tui_button *)base;
	tui_rect r = b->base.rect;

	/*
	 * State priority logic:
	 *   The user is pressing the button right now -> PRESSED style.
	 *   Otherwise, the button is focused or hovered -> HOVER style.
	 *   Otherwise -> NORMAL style.
	 *
	 *   This ordering is important: pressing is a more direct action
	 *   than hovering, so it wins visually.
	 */
	tui_style s = b->style_normal;
	if (b->is_pressing)      s = b->style_pressed;
	else if (b->base.focused) s = b->style_hover;

	/* Fill the background with the chosen style. */
	tui_canvas_fill(c, r, ' ', s);

	/* Draw the border, if enabled. */
	if (b->border.enabled && r.w > 2 && r.h > 2) {
		tui_canvas_put(c, r.x,           r.y,           b->border.tl, b->border_style);
		tui_canvas_put(c, r.x + r.w - 1, r.y,           b->border.tr, b->border_style);
		tui_canvas_put(c, r.x,           r.y + r.h - 1, b->border.bl, b->border_style);
		tui_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, b->border.br, b->border_style);
		tui_canvas_hline(c, r.x + 1, r.y,           r.w - 2, b->border.h, b->border_style);
		tui_canvas_hline(c, r.x + 1, r.y + r.h - 1, r.w - 2, b->border.h, b->border_style);
		tui_canvas_vline(c, r.x,           r.y + 1, r.h - 2, b->border.v, b->border_style);
		tui_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, b->border.v, b->border_style);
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
	tui_canvas_text(c, tx, ty, b->label, s);
}

static int button_handle_key(tui_widget *base, int key)
{
	tui_button *b = (tui_button *)base;
	if (!b->base.focused) return 0;

	/* Enter, Space, or Carriage Return trigger the click. */
	if (key == '\n' || key == '\r' || key == ' ') {
		if (b->on_click) b->on_click(b->on_click_user);
		return 1;
	}
	return 0;
}

static int button_handle_mouse(tui_widget *base, tui_mouse_event ev,
							   int x, int y)
{
	tui_button *b = (tui_button *)base;
	int inside = tui_rect_contains(b->base.rect, x, y);

	/*
	 * Hover logic:
	 *   We update `focused` on MOVE so the button looks highlighted
	 *   when the mouse is over it. This is a common UI pattern.
	 */
	if (ev == TUI_MOUSE_EVENT_MOVE) {
		int old_focus = b->base.focused;
		b->base.focused = inside;
		return old_focus != inside;
	}

	/*
	 * Press logic:
	 *   If the user presses inside, we set the pressed state. The
	 *   actual click (on_click callback) is NOT fired yet.
	 */
	if (ev == TUI_MOUSE_EVENT_PRESS && inside) {
		b->is_pressing = 1;
		return 1;
	}

	/*
	 * Release logic:
	 *   The click only fires if the release happens inside the
	 *   button. If the user drags off the button before releasing,
	 *   it cancels the click. This matches native desktop behavior.
	 */
	if (ev == TUI_MOUSE_EVENT_RELEASE) {
		if (b->is_pressing && inside && b->on_click)
			b->on_click(b->on_click_user);
		b->is_pressing = 0;
		return 1;
	}

	return 0;
}

static void button_destroy(tui_widget *base)
{
	tui_button *b = (tui_button *)base;
	free(b->label);
	free(b);
}

tui_button *tui_button_new(const char *label, tui_button_cb cb,
						   void *user)
{
	tui_button *b = calloc(1, sizeof(*b));
	if (!b) return NULL;

	b->base.vt.draw         = button_draw;
	b->base.vt.handle_key   = button_handle_key;
	b->base.vt.handle_mouse = button_handle_mouse;
	b->base.vt.destroy      = button_destroy;

	b->label        = strdup(label);
	b->on_click     = cb;
	b->on_click_user = user;

	b->style_normal  = tui_style_make(TUI_COLOR_DEFAULT,
									  TUI_COLOR_DEFAULT, 0);
	b->style_hover   = tui_style_make(TUI_COLOR_DEFAULT,
									  TUI_COLOR_DEFAULT, TUI_ATTR_BOLD);
	b->style_pressed = tui_style_make(0, 7, TUI_ATTR_BOLD);
	b->border        = tui_border_single();
	b->border_style  = tui_style_default();

	/* Default size: wide enough for "OK", tall enough for a frame. */
	b->base.rect = tui_rect_make(0, 0, 15, 3);
	return b;
}

void tui_button_set_size(tui_button *b, int w, int h)
{
	if (!b) return;
	b->base.rect.w = w;
	b->base.rect.h = h;
}

void tui_button_set_styles(tui_button *b, tui_style normal,
						   tui_style hover, tui_style pressed)
{
	if (!b) return;
	b->style_normal  = normal;
	b->style_hover   = hover;
	b->style_pressed = pressed;
}

void tui_button_set_border(tui_button *b, tui_border_style border,
						   tui_style border_style)
{
	if (!b) return;
	b->border       = border;
	b->border_style = border_style;
}
