#include "widget/border.h"
#include "widget/inputarea.h"
#include <stdlib.h>
#include <string.h>

/*
 * inputarea.c - Implementation of the single-line text input.
 *
 * The input area manages a byte buffer, a cursor position, and a
 * horizontal scroll offset. It supports printable ASCII insertion,
 * backspace deletion, left/right cursor movement, and click-to-place
 * cursor.
 *
 * The text is drawn clipped to the inner area (minus border). If the
 * text is longer than the available width, only the portion from
 * `scroll_x` onwards is drawn.
 *
 * The cursor is drawn as an underscore ('_') at `cursor_pos`. If the
 * cursor moves beyond the visible area, `scroll_x` is adjusted to
 * keep it in view.
 */

/*
 * input_draw - Render the input area on the canvas.
 *
 * Steps:
 *   1. Fetch the current widget state (normal, hover, focused, disabled).
 *   2. Fill background and draw border if enabled.
 *   3. Calculate the inner drawing area (accounting for padding).
 *   4. Draw the visible portion of the text buffer.
 *   5. If focused, draw the cursor as an underscore.
 */
static void input_draw(flv_widget *base, flv_canvas *c)
{
	flv_inputarea *ia = (flv_inputarea *)base;
	flv_rect r = ia->base.rect;

	/* Fetch the current visual state (normal, hover, focused, or disabled) */
	flv_widget_state *state = flv_widget_get_state(base);

	/* Fill background */
	flv_canvas_fill(c, r, ' ', state->bg);

	/* Draw border if enabled */
	if (state->border.enabled && r.w > 2 && r.h > 2)
	{
		flv_canvas_put(c, r.x,           r.y,           state->border.tl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y,           state->border.tr, state->border_color);
		flv_canvas_put(c, r.x,           r.y + r.h - 1, state->border.bl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, state->border.br, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y,           r.w - 2, state->border.h, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y + r.h - 1, r.w - 2, state->border.h, state->border_color);
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2, state->border.v, state->border_color);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, state->border.v, state->border_color);
	}

	/* Calculate inner area for text */
	int pad_x = state->border.enabled ? 1 : 0;
	int pad_y = state->border.enabled ? 1 : 0;
	int draw_x = r.x + pad_x;
	int draw_y = r.y + pad_y + ((r.h - pad_y * 2) / 2);
	int max_w  = r.w - (pad_x * 2);

	/* Draw text with horizontal scrolling */
	int start = ia->scroll_x;
	for (int i = 0; i < max_w && start + i < ia->len; i++)
	{
		flv_canvas_put(c, draw_x + i, draw_y,
					   (unsigned char)ia->buffer[start + i], state->bg);
	}

	/* Draw cursor if focused */
	if (ia->base.focused)
	{
		int cursor_x = draw_x + (ia->cursor_pos - ia->scroll_x);
		if (cursor_x >= draw_x && cursor_x < draw_x + max_w)
		{
			flv_canvas_put(c, cursor_x, draw_y, '_', state->bg);
		}
	}
}

/*
 * input_handle_key - Process keyboard input.
 *
 * - Ignores keys if the widget is disabled or not focused.
 * - Ignores Up/Down (single-line).
 * - Left/Right move the cursor and adjust scroll_x if needed.
 * - Backspace deletes the character before the cursor.
 * - Printable ASCII (32..126) is inserted at the cursor position.
 *
 * Insertion logic:
 *   1. Ensure capacity (realloc if necessary).
 *   2. Shift the tail of the buffer one byte to the right using memmove.
 *   3. Write the new character and advance cursor and length.
 *   4. Adjust scroll_x if the cursor moves beyond the visible area.
 */
static int input_handle_key(flv_widget *base, int key)
{
	flv_inputarea *ia = (flv_inputarea *)base;
	if (!ia->base.enabled || !ia->base.focused) return 0;

	int pad_x = ia->base.theme.focused.border.enabled ? 1 : 0;
	int max_w = ia->base.rect.w - (pad_x * 2);

	if (key == 0403 || key == 0402) return 0; /* Ignore Up/Down */

	if (key == 0404 || key == 0405)       /* Left/Right */
	{
		if (key == 0404 && ia->cursor_pos > 0) ia->cursor_pos--;
		if (key == 0405 && ia->cursor_pos < ia->len) ia->cursor_pos++;

		if (ia->cursor_pos < ia->scroll_x)
			ia->scroll_x = ia->cursor_pos;
		if (ia->cursor_pos >= ia->scroll_x + max_w)
			ia->scroll_x = ia->cursor_pos - max_w + 1;
		return 1;
	}

	if (key == 0407 || key == 0177) /* Backspace */
	{
		if (ia->cursor_pos > 0)
		{
			memmove(&ia->buffer[ia->cursor_pos - 1], &ia->buffer[ia->cursor_pos], ia->len - ia->cursor_pos + 1);
			ia->cursor_pos--;
			ia->len--;
			return 1;
		}
	}

	if (key >= 32 && key <= 126) /* Printable ASCII */
	{
		if (ia->len + 1 >= ia->cap)
		{
			int new_cap = ia->cap ? ia->cap * 2 : 64;
			char *tmp = realloc(ia->buffer, new_cap);
			if (!tmp) return 0;
			ia->buffer = tmp;
			ia->cap    = new_cap;
		}

		memmove(&ia->buffer[ia->cursor_pos + 1], &ia->buffer[ia->cursor_pos], ia->len - ia->cursor_pos + 1);
		ia->buffer[ia->cursor_pos] = (char)key;
		ia->cursor_pos++;
		ia->len++;

		if (ia->cursor_pos >= ia->scroll_x + max_w)
		{
			ia->scroll_x = ia->cursor_pos - max_w + 1;
		}
		return 1;
	}
	return 0;
}

/*
 * input_handle_mouse - Process mouse input.
 *
 * - MOVE updates the hover state.
 * - CLICK calculates the clicked character position based on the
 *   horizontal offset within the inner drawing area, accounting for
 *   the scroll offset, and moves the cursor there.
 */
static int input_handle_mouse(flv_widget *base, flv_mouse_event ev, int x, int y)
{
	flv_inputarea *ia = (flv_inputarea *)base;

	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		int old = base->hovered;
		base->hovered = flv_rect_contains(base->rect, x, y);
		return (old != base->hovered);
	}

	if (ev == FLV_MOUSE_EVENT_CLICK && flv_rect_contains(base->rect, x, y))
	{
		int pad_x = ia->base.theme.focused.border.enabled ? 1 : 0;
		int rel_x = x - (base->rect.x + pad_x);
		int new_pos = ia->scroll_x + rel_x;
		if (new_pos < 0) new_pos = 0;
		if (new_pos > ia->len) new_pos = ia->len;
		ia->cursor_pos = new_pos;
		return 1;
	}
	return 0;
}

/*
 * input_destroy - Free the input area's buffer and the widget itself.
 */
static void input_destroy(flv_widget *base)
{
	flv_inputarea *ia = (flv_inputarea *)base;
	free(ia->buffer);
	free(ia);
}

/*
 * flv_inputarea_new - Allocate and initialize an input area.
 *
 * Allocates the initial buffer (64 bytes), sets up the vtable, and
 * configures the default theme (no border, blue hover, white-on-blue
 * focus).
 */
flv_inputarea *flv_inputarea_new(int width)
{
	flv_inputarea *ia = calloc(1, sizeof(*ia));
	if (!ia) return NULL;

	ia->base.vt.draw         = input_draw;
	ia->base.vt.handle_key   = input_handle_key;
	ia->base.vt.handle_mouse = input_handle_mouse;
	ia->base.vt.destroy      = input_destroy;

	/* Widgets are enabled by default; calloc leaves this at 0. */
	ia->base.enabled = 1;

	ia->cap    = 64;
	ia->buffer = calloc(1, ia->cap);
	if (!ia->buffer) { free(ia); return NULL; }

	/* Default theme: no border, simple colors */
	ia->base.theme.normal.border = flv_border_none();
	ia->base.theme.normal.bg     = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	ia->base.theme.hover.border  = flv_border_none();
	ia->base.theme.hover.bg      = flv_style_make(FLV_COLOR_DEFAULT, 4, FLV_ATTR_BOLD); /* blue */

	ia->base.theme.focused.border = flv_border_none();
	ia->base.theme.focused.bg     = flv_style_make(15, 4, FLV_ATTR_BOLD);                /* white on blue */

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&ia->base);

	ia->base.rect = flv_rect_make(0, 0, width, 1);
	return ia;
}

/*
 * flv_inputarea_set_text - Replace the buffer contents.
 *
 * Reallocates the buffer if the new text does not fit. Copies the
 * string, moves the cursor to the end, and resets the scroll offset.
 */
void flv_inputarea_set_text(flv_inputarea *ia, const char *text)
{
	if (!ia || !text) return;
	size_t n = strlen(text);

	if (n + 1 > (size_t)ia->cap)
	{
		char *tmp = realloc(ia->buffer, n + 1);
		if (!tmp) return;
		ia->buffer = tmp;
		ia->cap    = (int)(n + 1);
	}
	memcpy(ia->buffer, text, n + 1);
	ia->len        = (int)n;
	ia->cursor_pos = (int)n;
	ia->scroll_x   = 0;
}

/*
 * flv_inputarea_get_text - Return the current text buffer.
 *
 * The pointer belongs to the input area and remains valid until the
 * next mutation (set_text, key input). The caller must not free it.
 */
const char *flv_inputarea_get_text(const flv_inputarea *ia)
{
	return ia ? ia->buffer : NULL;
}
