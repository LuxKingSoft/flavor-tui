#include "widget/border.h"
#include "widget/inputarea.h"
#include <stdlib.h>
#include <string.h>

static void input_draw(tui_widget *base, tui_canvas *c)
{
	tui_inputarea *ia = (tui_inputarea *)base;
	tui_rect r = ia->base.rect;

	/* Choose the style based on focus state. */
	tui_style s = ia->base.focused ? ia->style_focused
	: ia->style_normal;

	tui_canvas_fill(c, r, ' ', s);

	/*
	 * Horizontal scroll logic:
	 *
	 *   buffer:  [A][B][C][D][E][F][G]
	 *   scroll_x = 2 (start at 'C')
	 *   max_w = 3
	 *
	 *   Visible:  [C][D][E]
	 *               ^
	 *               draw_x
	 *
	 *   The +1 on draw_x accounts for the 1-cell left padding that
	 *   makes the text not touch the border directly.
	 */
	int draw_x  = r.x + 1;
	int max_w   = r.w - 2;
	int start   = ia->scroll_x;

	for (int i = 0; i < max_w && start + i < ia->len; i++) {
		tui_canvas_put(c, draw_x + i, r.y + (r.h / 2),
					   (unsigned char)ia->buffer[start + i], s);
	}

	/*
	 * Cursor logic:
	 *
	 *   The cursor is drawn as an underscore '_' at the current
	 *   position. If the cursor is scrolled off-screen (e.g., the
	 *   user typed a very long string), we simply don't draw it.
	 *
	 *   A real terminal cursor would require coordinating with the
	 *   backend and restoring it on every redraw. The underscore is
	 *   simpler, portable, and never conflicts with the backend.
	 */
	if (ia->base.focused) {
		int cursor_x = draw_x + (ia->cursor_pos - ia->scroll_x);
		if (cursor_x >= draw_x && cursor_x < draw_x + max_w)
			tui_canvas_put(c, cursor_x, r.y + (r.h / 2), '_', s);
	}
}

static int input_handle_key(tui_widget *base, int key)
{
	tui_inputarea *ia = (tui_inputarea *)base;
	if (!ia->base.focused) return 0;

	/* Up/Down are ignored: this is a single-line field. */
	if (key == 0403 || key == 0402) return 0;

	/*
	 * Left/Right move the cursor by one byte.
	 *
	 * Scroll adjustment:
	 *   If the cursor moves left past the visible window, we scroll
	 *   left. If it moves right past the visible window, we scroll
	 *   right. The formula:
	 *       scroll_x = cursor_pos - rect.w + 3
	 *   keeps the cursor at the right edge with a small margin.
	 */
	if (key == 0404 || key == 0405) {
		if (key == 0404 && ia->cursor_pos > 0) ia->cursor_pos--;
		if (key == 0405 && ia->cursor_pos < ia->len) ia->cursor_pos++;

		if (ia->cursor_pos < ia->scroll_x)
			ia->scroll_x = ia->cursor_pos;
		if (ia->cursor_pos >= ia->scroll_x + ia->base.rect.w - 2)
			ia->scroll_x = ia->cursor_pos - ia->base.rect.w + 3;
		return 1;
	}

	/* Backspace deletes the character before the cursor. */
	if (key == 0407 || key == 0177) {
		if (ia->cursor_pos > 0) {
			memmove(&ia->buffer[ia->cursor_pos - 1],
					&ia->buffer[ia->cursor_pos],
		   ia->len - ia->cursor_pos + 1);
			ia->cursor_pos--;
			ia->len--;
			return 1;
		}
	}

	/*
	 * Printable ASCII insertion.
	 *
	 * The buffer is a byte array. When inserting at position P, we
	 * shift the tail (from P to the end) one byte to the right, then
	 * write the new character at P. This is the standard array
	 * insertion algorithm.
	 *
	 * Note: UTF-8 multibyte input is not currently supported. Each
	 * key press inserts exactly one byte.
	 */
	if (key >= 32 && key <= 126) {
		if (ia->len + 1 >= ia->cap) {
			int new_cap = ia->cap ? ia->cap * 2 : 64;
			char *tmp = realloc(ia->buffer, new_cap);
			if (!tmp) return 0;
			ia->buffer = tmp;
			ia->cap    = new_cap;
		}

		memmove(&ia->buffer[ia->cursor_pos + 1],
				&ia->buffer[ia->cursor_pos],
		  ia->len - ia->cursor_pos + 1);
		ia->buffer[ia->cursor_pos] = (char)key;
		ia->cursor_pos++;
		ia->len++;

		if (ia->cursor_pos >= ia->scroll_x + ia->base.rect.w - 2)
			ia->scroll_x = ia->cursor_pos - ia->base.rect.w + 3;
		return 1;
	}
	return 0;
}

static int input_handle_mouse(tui_widget *base, tui_mouse_event ev,
							  int x, int y)
{
	tui_inputarea *ia = (tui_inputarea *)base;

	/*
	 * Click positioning logic:
	 *
	 *   The click gives an absolute x coordinate. We convert it to
	 *   a byte offset by:
	 *     1. Subtracting the left padding (rect.x + 1).
	 *     2. Adding the current scroll offset.
	 *     3. Clamping to [0, len].
	 */
	if (ev == TUI_MOUSE_EVENT_CLICK &&
		tui_rect_contains(ia->base.rect, x, y)) {
		int rel_x   = x - (ia->base.rect.x + 1);
	int new_pos = ia->scroll_x + rel_x;
	if (new_pos < 0) new_pos = 0;
	if (new_pos > ia->len) new_pos = ia->len;
	ia->cursor_pos = new_pos;
		return 1;
		}
		return 0;
}

static void input_destroy(tui_widget *base)
{
	tui_inputarea *ia = (tui_inputarea *)base;
	free(ia->buffer);
	free(ia);
}

tui_inputarea *tui_inputarea_new(int width)
{
	tui_inputarea *ia = calloc(1, sizeof(*ia));
	if (!ia) return NULL;

	ia->base.vt.draw         = input_draw;
	ia->base.vt.handle_key   = input_handle_key;
	ia->base.vt.handle_mouse = input_handle_mouse;
	ia->base.vt.destroy      = input_destroy;

	ia->cap    = 64;
	ia->buffer = calloc(1, ia->cap);
	if (!ia->buffer) { free(ia); return NULL; }

	ia->style_normal  = tui_style_make(TUI_COLOR_DEFAULT,
									   TUI_COLOR_DEFAULT, 0);
	ia->style_focused = tui_style_make(TUI_COLOR_DEFAULT,
									   TUI_COLOR_DEFAULT,
									TUI_ATTR_REVERSE);
	ia->base.rect = tui_rect_make(0, 0, width, 1);
	return ia;
}

void tui_inputarea_set_text(tui_inputarea *ia, const char *text)
{
	if (!ia || !text) return;
	size_t n = strlen(text);

	if (n + 1 > (size_t)ia->cap) {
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

const char *tui_inputarea_get_text(const tui_inputarea *ia)
{
	return ia ? ia->buffer : NULL;
}
