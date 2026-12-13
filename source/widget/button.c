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
 *   - Keyboard: Enter, Space, or Carriage Return calls
 *     flv_widget_emit_click(), which fires base.on_click and starts
 *     the 150ms pressed flash (only if theme.active differs from
 *     theme.normal).
 *   - Mouse: PRESS starts a sticky flash (visual feedback for as
 *     long as the button is held). RELEASE clears the sticky flash.
 *     If the release happens inside the button, the dispatcher then
 *     emits CLICK, which calls flv_widget_emit_click() and starts
 *     the 150ms flash. If the release happens outside (slide-off),
 *     no CLICK is emitted and on_click does not fire.
 */

/*
 * button_draw - Render the button on the canvas.
 *
 * The button uses the widget state (normal, hover, focused, pressed,
 * disabled) to determine its background and border. The pressed
 * state is returned by flv_widget_get_state() while a flash is
 * active: brief (150ms) after keyboard activation or a completed
 * click, sticky (until RELEASE) while the mouse is held. When the
 * widget is disabled (base.enabled == 0), flv_widget_get_state
 * returns theme.disabled and the pressed flash is never shown
 * because the click handler is not reached.
 *
 * The label is centered horizontally and vertically within the rect.
 * The horizontal centering uses flv_utf8_strlen to count visual
 * characters, not bytes, so multibyte labels are aligned correctly.
 */
static void button_draw(flv_widget *base, flv_canvas *c)
{
	flv_button *b = (flv_button *)base;
	flv_rect    r = b->base.rect;

	const flv_widget_state *state = flv_widget_get_state(base);
	flv_style        s    = state->bg;
	flv_border_style bst  = state->border;
	flv_style        bc   = state->border_color;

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

	/*
	 * Self-clip the label to the button's content rect (rect minus
	 * the border, if any). Two failure modes this fixes:
	 *
	 *   1. Label wider than the rect: the label would spill out
	 *      when the parent does not clip (VISIBLE layout, root
	 *      canvas). Border and neighboring pixels would be
	 *      overwritten. With a parent that DOES clip, the label
	 *      was already truncated, so this is only a hardening
	 *      change for the no-clip case.
	 *
	 *   2. Label exactly as wide as the rect but the button has
	 *      a border: centering places the first and last glyph
	 *      over the border cells, replacing ┌ / ┐. With the
	 *      content clip, those edge glyphs are silently clipped
	 *      and the border remains intact.
	 *
	 * The centering math is unchanged (still centers over `r`);
	 * only the draw region is tightened. This mirrors textbox_draw's
	 * pattern.
	 */
	flv_clip old_clip = flv_canvas_get_clip(c);
	flv_rect content  = (bst.enabled && r.w > 2 && r.h > 2)
	? flv_rect_make(r.x + 1, r.y + 1, r.w - 2, r.h - 2)
	: r;
	flv_clip text_clip = {
		flv_rect_intersect(old_clip.x, content),
		flv_rect_intersect(old_clip.y, content)
	};
	flv_canvas_set_clip(c, text_clip);

	/* Center the label (using utf8 length for multibyte characters) */
	int len = flv_utf8_strlen(b->label);
	int tx  = r.x + (r.w - len) / 2;
	int ty  = r.y + (r.h / 2);
	flv_canvas_text(c, tx, ty, b->label, s);

	flv_canvas_set_clip(c, old_clip);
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
 * PRESS: If inside the button, starts a sticky flash (visual feedback
 *        for as long as the mouse is held) and returns 1 so the
 *        dispatcher captures the pointer.
 * RELEASE: Clears the sticky flash and returns 1. The click callback
 *          is NOT fired here; it is fired by the global dispatcher on
 *          the following FLV_MOUSE_EVENT_CLICK, which also starts the
 *          150ms flash. This prevents double-firing if the terminal
 *          sends both RELEASE and CLICK events, and it handles
 *          slide-off correctly: the sticky is stopped on RELEASE
 *          whether inside or outside the button, but the dispatcher
 *          only emits CLICK when the release was inside.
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
		/*
		 * Sticky flash: visual feedback for as long as the mouse is
		 * held. Cleared on the matching RELEASE (whether inside or
		 * outside the button), so slide-off-to-cancel still ends the
		 * pressed state cleanly.
		 */
		flv_widget_flash_sticky(base);
		return 1;
	}

	if (ev == FLV_MOUSE_EVENT_RELEASE) {
		/*
		 * Always clear the sticky flash. If the release was inside
		 * the button, the dispatcher will emit a CLICK immediately
		 * after, which starts the 150ms flash (flv_widget_emit_click).
		 * If the release was outside (slide-off), no CLICK is emitted
		 * and the button simply returns to its normal/hover state.
		 */
		flv_widget_flash_stop(base);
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

	/* Widgets are enabled and not clicked by default
	 * (calloc sets them to 0 -> FALSE)
	 */
	b->base.enabled  = 1;
	b->base.tab_stop = 1;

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

	b->base.theme.focus.border = flv_border_double();
	b->base.theme.focus.bg     = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
												  FLV_ATTR_BOLD);
	b->base.theme.focus.border_color = flv_style_default();

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&b->base);
	b->base.theme.active = b->base.theme.normal;

	/* Button-specific: default pressed is bright (was style_pressed). */
	b->base.theme.active.bg = flv_style_make(0, 7, FLV_ATTR_BOLD);
	b->base.theme.active.border = flv_border_double();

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

void flv_button_set_label(flv_button *b, const char *label)
{
	if (!b) return;
	free(b->label);
	b->label = label ? strdup(label) : NULL;
}
