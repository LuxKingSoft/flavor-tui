#include "widget/button.h"
#include "event/keys.h"
#include "core/utf8.h"       /* For flv_utf8_strlen */
#include <stdlib.h>
#include <string.h>

/*
 * button.c - Implementation of the interactive push button.
 *
 * The button is a leaf widget. It draws a label centered in its
 * rect, an optional border based on the current widget state, and
 * handles keyboard and mouse input to trigger a click event.
 *
 * Click event flow:
 *   - Keyboard: Enter, Space, or Carriage Return fires the generic
 *     click event directly.
 *   - Mouse: PRESS sets the pressed state, RELEASE clears it. The
 *     actual click callback is fired by the global mouse dispatcher
 *     on FLV_MOUSE_EVENT_CLICK, which ensures a single callback per
 *     complete click gesture.
 */

/*
 * button_draw - Render the button on the canvas.
 *
 * The button uses the widget state (normal, hover, focused, disabled)
 * to determine its background and border. If the user is pressing
 * the mouse button, the `style_pressed` overrides the background to
 * provide visual feedback.
 *
 * The label is centered horizontally and vertically within the rect.
 * The horizontal centering uses flv_utf8_strlen to count visual
 * characters, not bytes, so multibyte labels are aligned correctly.
 */
static void button_draw(flv_widget *base, flv_canvas *c)
{
	flv_button *b = (flv_button *)base;
	flv_rect r = b->base.rect;

	/* get_state resolves normal/hover/focused/pressed flash */
	const flv_widget_state *state = flv_widget_get_state(base);
	flv_style        s    = state->bg;
	flv_border_style bst  = state->border;
	flv_style        bc   = state->border_color;

	/* Busy is a button-specific override on top of the state.
	 *
	 * Style priority:
	 *   1. busy     (user-controlled, persistent)
	 *   2. pressing (mouse-only, transient)
	 *   3. theme    (normal/hover/focused/disabled)
	 *
	 * busy wins over pressing because a user clicking PRESS then
	 * triggering an async op that sets is_busy=1 should see the
	 * busy style, not the momentary press.
	 */
	if (b->is_busy)
	{
		s = b->style_busy;
		bc.attrs |= FLV_ATTR_DIM;
	}

	/* Fill the background */
	flv_canvas_fill(c, r, ' ', s);

	/* Draw the border using the current theme state */
	if (bst.enabled && r.w > 2 && r.h > 2) {
		flv_canvas_put(  c, r.x,           r.y,                    bst.tl, bc);
		flv_canvas_put(  c, r.x + r.w - 1, r.y,                    bst.tr, bc);
		flv_canvas_put(  c, r.x,           r.y + r.h - 1,          bst.bl, bc);
		flv_canvas_put(  c, r.x + r.w - 1, r.y + r.h - 1,          bst.br, bc);
		flv_canvas_hline(c, r.x + 1,       r.y,           r.w - 2, bst.h, bc);
		flv_canvas_hline(c, r.x + 1,       r.y + r.h - 1, r.w - 2, bst.h, bc);
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2,       bst.v, bc);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2,       bst.v, bc);
	}

	/* Center the label (using utf8 length for multibyte characters) */
	int len = flv_utf8_strlen(b->label);
	int tx  = r.x + (r.w - len) / 2;
	int ty  = r.y + (r.h / 2);
	flv_canvas_text(c, tx, ty, b->label, s);
}

/*
 * button_handle_key - Process keyboard input.
 *
 * Only responds when the button is both enabled and focused.
 * Enter, Space, and Carriage Return trigger the click event via
 * flv_widget_emit_click.
 */
static int button_handle_key(flv_widget *base, int key)
{
	flv_button *b = (flv_button *)base;
	if (!b->base.enabled || !b->base.focused) return 0;

	/* Busy swallows every activation key. Other keys pass through. */
	if (b->is_busy)
	{
		/* Returns 1 to mark the event as consumed */
		if (key == FLV_KEY_ENTER || key == FLV_KEY_LINEFEED ||
			key == FLV_KEY_SPACE)
		{
			return 1;
		}
		return 0;
	}

	if (key == FLV_KEY_ENTER || key == FLV_KEY_LINEFEED ||
		key == FLV_KEY_SPACE)
	{
		/* emit_click starts the 150ms flash automatically. */
		flv_widget_emit_click(base);
		return 1;
	}
	return 0;
}

/*
 * button_handle_mouse - Process mouse input.
 *
 * MOVE: Updates the hover state.
 * PRESS: If inside the button, sets `is_pressing` for visual feedback.
 * RELEASE: Clears `is_pressing`. The click callback is NOT fired here;
 *          it is fired by the global dispatcher on FLV_MOUSE_EVENT_CLICK.
 *          This prevents double-firing if the terminal sends both
 *          RELEASE and CLICK events.
 */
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
		return 1;
	}

	if (ev == FLV_MOUSE_EVENT_RELEASE) {
		/*
		 * Only clear the pressed visual. The click callback fires
		 * later, on FLV_MOUSE_EVENT_CLICK, from the dispatcher
		 * through base.on_click. Doing it here would double-fire.
		 */
		return 1;
	}

	return 0;
}

/*
 * button_destroy - Free the button and its resources.
 */
static void button_destroy(flv_widget *base)
{
	flv_button *b = (flv_button *)base;
	free(b->label);
	free(b);
}

/*
 * flv_button_new - Allocate and initialize a button.
 *
 * Sets up the vtable, enables the widget, copies the label, and
 * registers the click callback in the generic widget event system
 * (base.on_click). The default theme is configured here.
 */
flv_button *flv_button_new(const char *label,
						   flv_widget_event_fn on_click,
						   void *user)
{
	flv_button *b = calloc(1, sizeof(*b));
	if (!b) return NULL;

	b->base.type            = FLV_WIDGET_TYPE_BUTTON;
	b->base.vt.draw         = button_draw;
	b->base.vt.handle_key   = button_handle_key;
	b->base.vt.handle_mouse = button_handle_mouse;
	b->base.vt.get_children = NULL;
	b->base.vt.destroy      = button_destroy;

	/* Widgets are enabled, not pressed or busy by default.
	 * (calloc sets them to 0 -> FALSE)
	 */
	b->base.enabled = 1;
	b->base.tab_stop = 1;
	b->is_busy     = 0;

	b->label = strdup(label);

	/* Generic widget event, shared by every widget. */
	b->base.on_click      = on_click;
	b->base.on_click_user = user;

	/* Default theme */
	b->base.theme.normal.border  = flv_border_single();
	b->base.theme.normal.bg      = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);
	b->base.theme.normal.border_color = flv_style_default();

	b->base.theme.hover.border   = flv_border_single();
	b->base.theme.hover.bg       = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	b->base.theme.hover.border_color = flv_style_default();

	b->base.theme.focused.border = flv_border_double();
	b->base.theme.focused.bg     = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
												  FLV_ATTR_BOLD);
	b->base.theme.focused.border_color = flv_style_default();

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&b->base);
	/* Default clicked state: normal style + REVERSE attribute */
	flv_widget_init_pressed_from_normal(&b->base);

	/* Button-specific: default pressed is bright (was style_pressed). */
	b->base.theme.pressed.bg = flv_style_make(0, 7, FLV_ATTR_BOLD);
	b->base.theme.pressed.border = flv_border_double();

	/* Busy: DIM on the normal theme, so it reads as "not clickable yet". */
	b->style_busy    = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
									  FLV_ATTR_DIM);

	/* Default size: wide enough for "OK", tall enough for a frame. */
	b->base.rect = flv_rect_make(0, 0, 15, 3);
	return b;
}

/*
 * flv_button_set_size - Set the explicit width and height of the button.
 *
 * Note that layout containers may override this size during their
 * layout pass, depending on their stretch policy.
 */
void flv_button_set_size(flv_button *b, int w, int h)
{
	if (!b) return;
	b->base.rect.w = w;
	b->base.rect.h = h;
}

void flv_button_set_busy(flv_button *b, int busy)
{
	if (!b) return;
	b->is_busy = busy ? 1 : 0;
	/* Do not touch is_pressing: the mouse may still be held. */
}

int flv_button_is_busy(const flv_button *b)
{
	return b ? b->is_busy : 0;
}

void flv_button_set_busy_style(flv_button *b, flv_style s)
{
	if (!b) return;
	b->style_busy = s;
}

void flv_button_set_label(flv_button *b, const char *label)
{
	if (!b) return;
	free(b->label);
	b->label = label ? strdup(label) : NULL;
}
