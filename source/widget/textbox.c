#include "widget/textbox.h"
#include "event/keys.h"
#include "core/utf8.h"
#include "core/regex.h"
#include <stdlib.h>
#include <errno.h>            /* ERANGE */
/*
 * textbox.c - Implementation of the generic multi-line text input.
 *
 * The textbox manages a flat byte buffer and maps it to visual lines
 * on the screen. It supports horizontal/vertical scrolling, word wrapping,
 * line wrapping, and single-line restrictions.
 *
 * The core challenge this widget solves is mapping the absolute byte
 * cursor position (`cursor_pos`) to a 2D visual coordinate (x, y) and
 * vice versa, while dynamically calculating if scrollbars are needed
 * based on the current content.
 */

/*
 * flv_visual_line - Represents a single line of text on the screen.
 *
 * start: The byte offset in the main buffer where this visual line begins.
 * len:   The number of codepoints to draw for this visual line.
 */
typedef struct
{
	int start;
	int len;
} flv_visual_line;

/*
 * on_vscroll_change - Callback invoked when the vertical scrollbar moves.
 */
static void on_vscroll_change(void *user, int new_offset)
{
	((flv_textbox *)user)->scroll_y = new_offset;
}

/*
 * on_hscroll_change - Callback invoked when the horizontal scrollbar moves.
 */
static void on_hscroll_change(void *user, int new_offset)
{
	((flv_textbox *)user)->scroll_x = new_offset;
}

/*
 * textbox_get_lines - Compute the visual lines for a given viewport width.
 *
 * If the textbox is in SINGLE_LINE mode, the entire buffer is treated
 * as one visual line, regardless of newline characters in the buffer.
 * Otherwise, it iterates through the buffer, respecting explicit newlines
 * and applying word-wrap or line-wrap logic based on the flags.
 *
 * Returns a dynamically allocated array of flv_visual_line structs.
 * The caller is responsible for freeing it.
 */
static flv_visual_line *textbox_get_lines(const flv_textbox *tb, int width,
										  int *out_count, int *out_max_width)
{
	if (tb->flags & FLV_TEXTBOX_SINGLE_LINE)
	{
		flv_visual_line *lines = malloc(sizeof(flv_visual_line));
		if (!lines) return NULL;
		lines[0].start = 0;
		lines[0].len = flv_utf8_strlen(tb->buffer);
		*out_count = 1;
		if (out_max_width) *out_max_width = lines[0].len;
		return lines;
	}

	int max_lines = tb->len + 1;
	flv_visual_line *lines = malloc(max_lines * sizeof(flv_visual_line));
	if (!lines) return NULL;

	int count = 0;
	int i = 0;
	int max_w = 0;

	while (i < tb->len)
	{
		int line_start = i;
		int last_space = -1;
		int visual_len = 0;

		while (i < tb->len)
		{
			/* Explicit newline forces a line break */
			if (tb->buffer[i] == '\n')
			{
				i++;
				break;
			}

			/* Check if we've hit the viewport width and wrapping is enabled */
			if ((tb->flags & (FLV_TEXTBOX_WORD_WRAP | FLV_TEXTBOX_LINE_WRAP)) && visual_len == width)
			{
				/*
				 * For word wrap, backtrack to the last space so the
				 * entire word moves to the next line.
				 */
				if ((tb->flags & FLV_TEXTBOX_WORD_WRAP) && last_space != -1 && last_space >= line_start)
				{
					i = last_space + 1;
					/* Recalculate visual length up to the space */
					visual_len = 0;
					const char *p = &tb->buffer[line_start];
					while (p < &tb->buffer[last_space])
					{
						flv_utf8_decode_next(&p);
						visual_len++;
					}
				}
				break;
			}

			if (tb->buffer[i] == ' ')
			{
				last_space = i;
			}

			const char *p = &tb->buffer[i];
			flv_utf8_decode_next(&p);
			i = p - tb->buffer;
			visual_len++;
		}

		if (visual_len > max_w) max_w = visual_len;
		lines[count].start = line_start;
		lines[count].len = visual_len;
		count++;
	}

	/* Ensure there's at least one line (e.g., empty text or trailing newline) */
	if (count == 0 || (tb->len > 0 && tb->buffer[tb->len - 1] == '\n'))
	{
		lines[count].start = tb->len;
		lines[count].len = 0;
		count++;
	}

	*out_count = count;
	if (out_max_width) *out_max_width = max_w;
	return lines;
}

/*
 * textbox_get_cursor_visual - Map the absolute cursor_pos to visual (x, y).
 *
 * Translates the byte offset `cursor_pos` into a row (y) and column (x)
 * relative to the visual lines array. It handles the edge case where the
 * cursor is exactly at the end of a wrapped line and should visually
 * appear at the start of the next line.
 */
static void textbox_get_cursor_visual(const flv_textbox *tb, flv_visual_line *lines, int count, int *out_x, int *out_y)
{
	for (int i = 0; i < count; i++)
	{
		int next_start = (i == count - 1) ? tb->len : lines[i+1].start;
		if (tb->cursor_pos >= lines[i].start && tb->cursor_pos <= next_start)
		{
			/* If exactly at the end of a line, check if it wraps to the next line */
			if (tb->cursor_pos == next_start && i < count - 1)
			{
				*out_x = 0;
				*out_y = i + 1;
				return;
			}
			int x = 0;
			const char *p = &tb->buffer[lines[i].start];
			while (p < &tb->buffer[tb->cursor_pos])
			{
				flv_utf8_decode_next(&p);
				x++;
			}
			*out_x = x;
			*out_y = i;
			return;
		}
	}
	*out_x = 0;
	*out_y = count - 1;
}

/*
 * textbox_set_cursor_visual - Map visual (x, y) back to absolute cursor_pos.
 *
 * Used when moving the cursor with arrow keys or clicking with the mouse.
 */
static void textbox_set_cursor_visual(flv_textbox *tb, flv_visual_line *lines,
									  int count, int x, int y)
{
	if (y < 0) y = 0;
	if (y >= count) y = count - 1;
	if (x < 0) x = 0;
	if (x > lines[y].len) x = lines[y].len;

	const char *p = &tb->buffer[lines[y].start];
	for (int i = 0; i < x; i++)
	{
		flv_utf8_decode_next(&p);
	}
	tb->cursor_pos = p - tb->buffer;
}

/*
 * textbox_measure - Helper to calculate lines, max width, and scrollbar presence.
 *
 * This encapsulates the iterative process of adding scrollbars.
 * Adding a vertical scrollbar reduces the available width, which might
 * cause more wrapping, which might require a horizontal scrollbar.
 * Since there are only 4 possible states (none, H, V, both), looping
 * a maximum of 3 times is guaranteed to reach a stable state.
 */
static flv_visual_line *textbox_measure(const flv_textbox *tb, int view_w, int view_h,
										int *out_count, int *out_max_w, int *out_text_w,
										int *out_text_h, int *out_has_hbar, int
										*out_has_vbar)
{
	int count = 0;
	int max_line_w = 0;
	flv_visual_line *lines = textbox_get_lines(tb, view_w, &count, &max_line_w);
	if (!lines) return NULL;

	int has_hbar = 0;
	int has_vbar = 0;
	int text_w = view_w;
	int text_h = view_h;

	/* Iterate to resolve the scrollbar cascade effect */
	for (int iter = 0; iter < 3; iter++)
	{
		int old_h = has_hbar, old_v = has_vbar;

		/*
		 * Check if vertical scrollbar is needed.
		 * With SINGLE_LINE, `count` is always 1 and `text_h >= 1`, so this
		 * branch never triggers; the mask is kept consistent by construction.
		 */
		if ((tb->flags & FLV_TEXTBOX_VSCROLL) && (count > text_h))
		{
			has_vbar = 1;
		}

		/*
		 * Check if horizontal scrollbar is needed (only if no wrapping and
		 * not in SINGLE_LINE mode).
		 *
		 * SINGLE_LINE is already masked out of tb->flags at construction and
		 * in set_flags(), so this guard is defensive: it protects against
		 * callers that mutate tb->flags directly. Without it, textbox_draw()
		 * would dereference a NULL tb->hscroll when has_hbar is true.
		 */
		if ((tb->flags & FLV_TEXTBOX_HSCROLL) &&
			(!(tb->flags & (FLV_TEXTBOX_WORD_WRAP | FLV_TEXTBOX_LINE_WRAP | FLV_TEXTBOX_SINGLE_LINE))) &&
			(max_line_w > text_w))
		{
			has_hbar = 1;
		}

		/* If no changes were made, we've reached the final state */
		if (has_hbar == old_h && has_vbar == old_v)
		{
			break;
		}

		/* Recalculate text area dimensions based on scrollbar presence */
		text_w = view_w - (has_vbar ? 1 : 0);
		text_h = view_h - (has_hbar ? 1 : 0);

		free(lines);
		lines = textbox_get_lines(tb, text_w, &count, &max_line_w);
		if (!lines) return NULL;
	}

	if (out_count)    *out_count    = count;
	if (out_max_w)    *out_max_w    = max_line_w;
	if (out_text_w)   *out_text_w   = text_w;
	if (out_text_h)   *out_text_h   = text_h;
	if (out_has_hbar) *out_has_hbar = has_hbar;
	if (out_has_vbar) *out_has_vbar = has_vbar;
	return lines;
}

/*
 * flv_textbox_ensure_visible - Adjust scroll offsets to keep the cursor on screen.
 *
 * This is the public API. It calculates the viewport dimensions
 * automatically based on the widget's current state and rect, then
 * adjusts scroll_x and scroll_y so the cursor remains visible.
 *
 * Call this after any manual modification of the buffer or cursor
 * (e.g., after flv_textbox_insert or flv_textbox_delete_back).
 */
void flv_textbox_ensure_visible(flv_textbox *tb)
{
	if (!tb) return;

	const flv_widget_state *state = flv_widget_get_state(&tb->base);
	int pad_x = state->border.enabled ? 1 : 0;
	int pad_y = state->border.enabled ? 1 : 0;
	int view_w = tb->base.rect.w - 2 * pad_x;
	int view_h = tb->base.rect.h - 2 * pad_y;
	if (view_w <= 0 || view_h <= 0) return;

	int count = 0, text_w = 0, text_h = 0;
	flv_visual_line *lines = textbox_measure(tb, view_w, view_h,
											 &count, NULL, &text_w, &text_h, NULL, NULL);
	if (!lines) return;

	int cx, cy;
	textbox_get_cursor_visual(tb, lines, count, &cx, &cy);

	/* Vertical visibility */
	if (cy < tb->scroll_y)
	{
		tb->scroll_y = cy;
	}
	else if (cy >= tb->scroll_y + text_h)
	{
		tb->scroll_y = cy - text_h + 1;
	}

	if (tb->scroll_y < 0) tb->scroll_y = 0;
	int max_scroll_y = count - text_h;
	if (max_scroll_y < 0) max_scroll_y = 0;
	if (tb->scroll_y > max_scroll_y) tb->scroll_y = max_scroll_y;

	/* Horizontal visibility (only relevant if not wrapping) */
	if (!(tb->flags & (FLV_TEXTBOX_WORD_WRAP | FLV_TEXTBOX_LINE_WRAP)))
	{
		if (cx < tb->scroll_x)
		{
			tb->scroll_x = cx;
		}
		else if (cx >= tb->scroll_x + text_w)
		{
			tb->scroll_x = cx - text_w + 1;
		}
		if (tb->scroll_x < 0) tb->scroll_x = 0;
	}

	free(lines);
}

/*
 * textbox_draw - Render the textbox, its borders, text, and scrollbars.
 *
 * This function handles canvas clipping to ensure text never overflows
 * into adjacent widgets or over the scrollbars. It also dynamically
 * inserts the caret character without overwriting the underlying text.
 */
static void textbox_draw(flv_widget *base, flv_canvas *c)
{
	flv_textbox *tb = (flv_textbox *)base;
	flv_rect r = tb->base.rect;
	if (r.w <= 0 || r.h <= 0) return;

	const flv_widget_state *state = flv_widget_get_state(base);

	/* Fill the entire widget rect with the background color */
	flv_canvas_fill(c, r, ' ', state->bg);

	int pad_x = state->border.enabled ? 1 : 0;
	int pad_y = state->border.enabled ? 1 : 0;

	/* Draw the border */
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

	int view_w = r.w - 2 * pad_x;
	int view_h = r.h - 2 * pad_y;
	if (view_w <= 0 || view_h <= 0) return;

	int count = 0, max_line_w = 0, text_w = 0, text_h = 0, has_hbar = 0, has_vbar = 0;
	flv_visual_line *lines = textbox_measure(tb, view_w, view_h, &count, &max_line_w,
											 &text_w, &text_h, &has_hbar, &has_vbar);
	if (!lines) return;

	/*
	 * Clip the text drawing to the viewport (widget rect minus
	 * border padding minus scrollbar reservations). This is what
	 * prevents the buffer from painting over the scrollbars when
	 * the buffer is longer than the visible window.
	 *
	 * Per-axis intersection: the textbox tightens BOTH axes to the
	 * same viewport rect, but it must preserve any per-axis state
	 * the parent set. Intersecting each axis separately does both
	 * jobs at once. The textbox itself never produces non-uniform
	 * clips; only layout does.
	 */
	flv_clip old_clip = flv_canvas_get_clip(c);
	flv_rect clip_rect = flv_rect_make(r.x + pad_x, r.y + pad_y, text_w, text_h);
	flv_clip new_clip = {
		flv_rect_intersect(old_clip.x, clip_rect),
		flv_rect_intersect(old_clip.y, clip_rect)
	};
	flv_canvas_set_clip(c, new_clip);

	/* Vertical centering logic */
	int start_y = 0;
	if ((tb->flags & FLV_TEXTBOX_VERTICAL_CENTER) && count < text_h)
	{
		start_y = (text_h - count) / 2;
	}

	int cx_v = -1, cy_v = -1;
	if (base->focused)
	{
		textbox_get_cursor_visual(tb, lines, count, &cx_v, &cy_v);
	}

	/*
	 * Use the active theme state as the base for the text, but strip
	 * REVERSE and UNDERLINE:
	 *
	 *   - REVERSE is meant to signal focus by inverting the cell.
	 *     If it leaked into the glyph style it would invert the
	 *     glyphs AGAIN, canceling the effect of the fill and making
	 *     the text look like it never got focus.
	 *   - UNDERLINE on every glyph would underline each character of
	 *     the buffer, not the field border. Users who want underlined
	 *     content set it on the buffer text, not on the theme.
	 *
	 * BOLD, DIM, BLINK and ITALIC are preserved because they make
	 * sense per-glyph and are commonly used to signal focus.
	 */
	flv_style text_style = state->bg;
	text_style.attrs &= ~(FLV_ATTR_REVERSE | FLV_ATTR_UNDERLINE);

	/* Draw the text and the caret */
	for (int i = 0; i < text_h - start_y; i++)
	{
		int line_idx = tb->scroll_y + i;
		if (line_idx >= count) break;

		flv_visual_line *vl = &lines[line_idx];
		int draw_y = r.y + pad_y + start_y + i;
		int draw_cx = (line_idx == cy_v) ? (cx_v - tb->scroll_x) : -1;

		/* Decode UTF-8 to draw complete characters */
		const char *p = &tb->buffer[vl->start];
		for (int j = 0; j < vl->len; j++)
		{
			unsigned int cp = flv_utf8_decode_next(&p);

			/* Masked display: replace the real codepoint with the
			 * mask character when masking is enabled. This is the
			 * visual side of <input type="password">. The buffer
			 * still holds the real characters, so validation,
			 * copy, and all other logic see the real text. */
			if (tb->mask_char) cp = tb->mask_char;

			int char_x = j - tb->scroll_x;

			/* Shift characters right if they are on or after the caret to make room */
			if (draw_cx >= 0 && char_x >= draw_cx)
			{
				char_x++;
			}
			if (char_x < 0 || char_x >= text_w) continue;
			flv_canvas_put(c, r.x + pad_x + char_x, draw_y, cp, text_style);
		}

		/* Draw the caret at its visual position */
		if (draw_cx >= 0 && draw_cx < text_w)
		{
			flv_canvas_put(c, r.x + pad_x + draw_cx, draw_y, tb->caret_char, text_style);
		}
	}

	/* Restore original clipping before drawing scrollbars */
	flv_canvas_set_clip(c, old_clip);

	if (has_vbar)
	{
		/* If both scrollbars are present, the vertical scrollbar extends
		 * one row down to fill the bottom-right corner. */
		tb->vscroll->base.rect = flv_rect_make(r.x + pad_x + text_w, r.y + pad_y, 1, text_h + (has_hbar ? 1 : 0));
		flv_scrollbar_set_state(tb->vscroll, count, text_h, tb->scroll_y);
		flv_widget_draw((flv_widget *)tb->vscroll, c);
	}

	if (has_hbar)
	{
		/* Horizontal scrollbar stops before the vertical scrollbar column */
		tb->hscroll->base.rect = flv_rect_make(r.x + pad_x, r.y + pad_y + text_h, text_w, 1);
		flv_scrollbar_set_state(tb->hscroll, max_line_w, text_w, tb->scroll_x);
		flv_widget_draw((flv_widget *)tb->hscroll, c);
	}

	free(lines);
}

/*
 * textbox_handle_key - Process keyboard input for cursor movement,
 *                      deletion, insertion, and page navigation.
 *
 * Supports UTF-8 multibyte input, moving by codepoints, and respecting
 * the SINGLE_LINE restriction. Uses the on_before_insert hook to allow
 * custom interception of raw character input.
 */
static int textbox_handle_key(flv_widget *base, int key)
{
	flv_textbox *tb = (flv_textbox *)base;
	if (!tb->base.enabled || !tb->base.focused) return 0;

	/*
	 * In SINGLE_LINE mode, ignore Enter.
	 * Let vertical navigation keys bubble up to the container.
	 */
	if (tb->flags & FLV_TEXTBOX_SINGLE_LINE)
	{
		if (key == FLV_KEY_ENTER || key == FLV_KEY_LINEFEED) return 1;
		if (key == FLV_KEY_UP || key == FLV_KEY_DOWN ||
			key == FLV_KEY_PAGE_UP || key == FLV_KEY_PAGE_DOWN) return 0;
	}

	int pad_x = tb->base.theme.focus.border.enabled ? 1 : 0;
	int pad_y = tb->base.theme.focus.border.enabled ? 1 : 0;
	int view_w = tb->base.rect.w - 2 * pad_x;
	int view_h = tb->base.rect.h - 2 * pad_y;
	if (view_w <= 0 || view_h <= 0) return 0;

	/* Get the current visual layout to map the cursor */
	int count = 0, text_w = 0, text_h = 0;
	flv_visual_line *lines = textbox_measure(tb, view_w, view_h, &count,
											 NULL, &text_w, &text_h, NULL, NULL);
	if (!lines) return 0;

	int cx, cy;
	textbox_get_cursor_visual(tb, lines, count, &cx, &cy);

	/* Up Arrow */
	if (key == FLV_KEY_UP)
	{
		if (cy > 0)
		{
			cy--;
			textbox_set_cursor_visual(tb, lines, count, cx, cy);
			free(lines);
			flv_textbox_ensure_visible(tb);
			return 1;
		}
		/*
		 * At the first visual line: bubble up to the container so
		 * the form can move focus to the previous field. Same rule
		 * as every code editor (VSCode, Sublime) at the start of
		 * the buffer, but here it also handles focus navigation.
		 */
		free(lines);
		return 0;
	}

	/* Down Arrow */
	if (key == FLV_KEY_DOWN)
	{
		if (cy < count - 1)
		{
			cy++;
			textbox_set_cursor_visual(tb, lines, count, cx, cy);
			free(lines);
			flv_textbox_ensure_visible(tb);
			return 1;
		}
		/* At the last visual line: bubble up. */
		free(lines);
		return 0;
	}

	/* Left Arrow */
	if (key == FLV_KEY_LEFT)
	{
		tb->cursor_pos = flv_utf8_prev(tb->buffer, tb->cursor_pos);
		free(lines);
		flv_textbox_ensure_visible(tb);
		return 1;
	}

	/* Right Arrow */
	if (key == FLV_KEY_RIGHT)
	{
		if (tb->cursor_pos < tb->len)
		{
			const char *p = &tb->buffer[tb->cursor_pos];
			flv_utf8_decode_next(&p);
			tb->cursor_pos = p - tb->buffer;
		}
		free(lines);
		flv_textbox_ensure_visible(tb);
		return 1;
	}

	/* Home, End, Page Up, Page Down */
	if (key == FLV_KEY_HOME)
	{
		tb->cursor_pos = lines[cy].start;
		free(lines); flv_textbox_ensure_visible(tb); return 1;
	}
	if (key == FLV_KEY_END)
	{
		textbox_set_cursor_visual(tb, lines, count, lines[cy].len, cy);
		free(lines); flv_textbox_ensure_visible(tb); return 1;
	}
	if (key == FLV_KEY_PAGE_UP)
	{
		int new_cy = cy - text_h;
		if (new_cy < 0) new_cy = 0;
		textbox_set_cursor_visual(tb, lines, count, cx, new_cy);
		free(lines); flv_textbox_ensure_visible(tb); return 1;
	}
	if (key == FLV_KEY_PAGE_DOWN)
	{
		int new_cy = cy + text_h;
		if (new_cy >= count) new_cy = count - 1;
		textbox_set_cursor_visual(tb, lines, count, cx, new_cy);
		free(lines); flv_textbox_ensure_visible(tb); return 1;
	}

	/* Free the lines array before handling text modification */
	free(lines);

	/* Backspace */
	if (key == FLV_KEY_DELETE || key == FLV_KEY_CTRL_H)
	{
		flv_textbox_delete_back(tb, 1);
		return 1;
	}

	/*
	 * Printable characters & Enter.
	 * Filter out reserved special key ranges (Navigation, F-Keys, ALT).
	 */
	if (key == FLV_KEY_ENTER || key == FLV_KEY_LINEFEED ||
		(key >= 32 && key != FLV_KEY_DELETE &&
		!(key >= 0x1000 && key <= 0x100F) &&
		!(key >= 0x2000 && key <= 0x200F) &&
		!(key >= 0x4000 && key <= 0x40FF)))
	{
		if ((key == FLV_KEY_ENTER || key == FLV_KEY_LINEFEED) &&
			(tb->flags & FLV_TEXTBOX_SINGLE_LINE)) return 1;

		/*
		 * Normalize the codepoint before the interceptor: Enter and
		 * Linefeed are two different key codes (0x0D / 0x0A) but both
		 * insert the same character ('\n'). The callback should see
		 * the codepoint that will end up in the buffer, not the raw
		 * key code, so an interceptor that checks for '\n' fires on
		 * both.
		 */
		unsigned int cp_to_insert;
		if (key == FLV_KEY_ENTER || key == FLV_KEY_LINEFEED)
			cp_to_insert = '\n';
		else
			cp_to_insert = (unsigned int)key;

		/* Interceptor hook */
		if (tb->on_before_insert)
		{
			if (tb->on_before_insert(tb, cp_to_insert,
				tb->on_before_insert_user))
			{
				/* Consumed by the user callback */
				return 1;
			}
		}

		char utf8_buf[5];  /* 4 UTF-8 bytes + NUL */
		int bytes = 0;

		if (cp_to_insert == '\n')
		{
			utf8_buf[0] = '\n';
			bytes = 1;
		}
		else
		{
			bytes = flv_utf8_encode(cp_to_insert, utf8_buf);
		}

		if (bytes > 0)
		{
			utf8_buf[bytes] = '\0';
			flv_textbox_insert(tb, utf8_buf);
		}
		return 1;
	}

	return 0;
}

/*
 * textbox_handle_mouse - Process mouse input.
 *
 * Prioritizes scrollbar interactions, then handles clicking to move
 * the cursor.
 */
static int textbox_handle_mouse(flv_widget *base, flv_mouse_event ev, int x, int y)
{
	flv_textbox *tb = (flv_textbox *)base;
	if (!tb->base.enabled) return 0;

	const flv_widget_state *state = flv_widget_get_state(base);
	int pad_x = state->border.enabled ? 1 : 0;
	int pad_y = state->border.enabled ? 1 : 0;
	int view_w = tb->base.rect.w - 2 * pad_x;
	int view_h = tb->base.rect.h - 2 * pad_y;
	if (view_w <= 0 || view_h <= 0) return 0;

	int count = 0, text_w = 0, text_h = 0;
	flv_visual_line *lines = textbox_measure(tb, view_w, view_h, &count,
											 NULL, &text_w, &text_h, NULL, NULL);
	if (!lines) return 0;

	/* Forward events to scrollbars first */
	if (tb->vscroll && tb->vscroll->base.rect.w > 0)
	{
		if (flv_widget_handle_mouse((flv_widget *)tb->vscroll, ev, x, y))
		{
			free(lines);
			return 1;
		}
	}

	if (tb->hscroll && tb->hscroll->base.rect.h > 0)
	{
		if (flv_widget_handle_mouse((flv_widget *)tb->hscroll, ev, x, y))
		{
			free(lines);
			return 1;
		}
	}

	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		int old = base->hovered;
		base->hovered = flv_rect_contains(base->rect, x, y);
		free(lines);
		return (old != base->hovered);
	}

	if (ev == FLV_MOUSE_EVENT_CLICK)
	{
		int click_x = x - (tb->base.rect.x + pad_x);
		int click_y = y - (tb->base.rect.y + pad_y);

		if (click_x >= 0 && click_x < text_w && click_y >= 0 && click_y < text_h)
		{
			/* The container (form/layout) handles focus propagation. */
			int line_idx = tb->scroll_y + click_y;
			if (line_idx < count)
			{
				int char_x = click_x + tb->scroll_x;
				textbox_set_cursor_visual(tb, lines, count, char_x, line_idx);
				flv_textbox_ensure_visible(tb);
				free(lines);
				return 1;
			}
		}
	}

	free(lines);
	return 0;
}

/*
 * textbox_destroy - Free the textbox and its owned resources.
 *
 * Releases the internal scrollbars, the owned regex (if any), the
 * text buffer, and the widget itself. A borrowed pattern set via
 * flv_textbox_set_pattern() is NOT freed: the caller still owns it.
 */
static void textbox_destroy(flv_widget *base)
{
	flv_textbox *tb = (flv_textbox *)base;
	if (tb->vscroll) flv_widget_destroy((flv_widget *)tb->vscroll);
	if (tb->hscroll) flv_widget_destroy((flv_widget *)tb->hscroll);
	if (tb->owned_pattern) flv_regex_free(tb->owned_pattern);
	free(tb->buffer);
	free(tb);
}

/*
 * flv_textbox_new - Allocate and initialize a textbox.
 */
flv_textbox *flv_textbox_new(int width, int height, int flags)
{
	flv_textbox *tb = calloc(1, sizeof(*tb));
	if (!tb) return NULL;

	/*
	 * SINGLE_LINE disables wrap and scroll behavior: the buffer is
	 * treated as one visual line and the widget never shows scrollbars.
	 * Mask the incompatible flags out so `tb->flags` reflects the
	 * effective behavior and no scrollbar objects are allocated that
	 * would never be drawn (see textbox.h).
	 */
	if (flags & FLV_TEXTBOX_SINGLE_LINE)
	{
		flags &= ~(FLV_TEXTBOX_HSCROLL | FLV_TEXTBOX_VSCROLL |
		FLV_TEXTBOX_WORD_WRAP | FLV_TEXTBOX_LINE_WRAP);
	}

	tb->base.type            = FLV_WIDGET_TYPE_TEXTBOX;
	tb->base.vt.draw         = textbox_draw;
	tb->base.vt.handle_key   = textbox_handle_key;
	tb->base.vt.handle_mouse = textbox_handle_mouse;
	tb->base.vt.get_children = NULL;
	tb->base.vt.destroy      = textbox_destroy;

	tb->base.enabled = 1;
	tb->base.tab_stop = 1;  // participates in parent Tab cycles

	tb->flags = flags;
	tb->caret_char = '|';
	tb->cap = 64;
	tb->buffer = calloc(1, tb->cap);
	if (!tb->buffer)
	{
		free(tb);
		return NULL;
	}

	if (flags & FLV_TEXTBOX_HSCROLL)
	{
		tb->hscroll = flv_scrollbar_new(FLV_SCROLLBAR_HORIZONTAL, on_hscroll_change, tb);
	}
	if (flags & FLV_TEXTBOX_VSCROLL)
	{
		tb->vscroll = flv_scrollbar_new(FLV_SCROLLBAR_VERTICAL, on_vscroll_change, tb);
	}

	/* Initialize border_color to make borders visible */
	tb->base.theme.normal.border = flv_border_single();
	tb->base.theme.normal.border_color = flv_style_default();
	tb->base.theme.normal.bg = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	tb->base.theme.hover.border = flv_border_single();
	tb->base.theme.hover.border_color = flv_style_default();
	tb->base.theme.hover.bg = flv_style_make(FLV_COLOR_DEFAULT, 4, 0);

	tb->base.theme.focus.border = flv_border_double();
	tb->base.theme.focus.border_color = flv_style_default();
	tb->base.theme.focus.bg = flv_style_make(15, 4, 0);

	flv_widget_init_disabled_from_normal(&tb->base);
	/*
	 * Textbox is not a button: clicking it positions the cursor,
	 * it does not "press" anything. Default to a no-op pressed
	 * state (same as normal) so no flash runs on click. Users who
	 * want the flash can assign theme.active explicitly.
	 */
	tb->base.theme.active = tb->base.theme.normal;

	tb->base.rect = flv_rect_make(0, 0, width, height);
	return tb;
}

/*
 * flv_textbox_set_text - Replace the buffer contents.
 *
 * Copies the string, moves the cursor to the start, and emits the
 * on_content_change event.
 */
void flv_textbox_set_text(flv_textbox *tb, const char *text)
{
	if (!tb || !text) return;
	size_t n = strlen(text);

	if (n + 1 > (size_t)tb->cap)
	{
		char *tmp = realloc(tb->buffer, n + 1);
		if (!tmp) return;
		tb->buffer = tmp;
		tb->cap = (int)(n + 1);
	}

	memcpy(tb->buffer, text, n + 1);
	tb->len = (int)n;
	tb->cursor_pos = 0;
	tb->scroll_x = 0;
	tb->scroll_y = 0;

	flv_textbox_ensure_visible(tb);

	flv_widget_emit_content_change(&tb->base);
}

const char *flv_textbox_get_text(const flv_textbox *tb)
{
	return tb ? tb->buffer : NULL;
}

/*
 * flv_textbox_set_flags - Change wrapping and scrolling behavior.
 */
void flv_textbox_set_flags(flv_textbox *tb, int flags)
{
	if (!tb) return;

	/*
	 * SINGLE_LINE disables wrap and scroll behavior (see textbox.h).
	 * Mask the incompatible flags here too, so that:
	 *   - no scrollbars are allocated for a single-line input, and
	 *   - ensure_visible() treats the text as horizontally scrollable
	 *     instead of "wrapped" (the wrap flags would otherwise hide
	 *     the horizontal auto-scroll path in that function).
	 */
	if (flags & FLV_TEXTBOX_SINGLE_LINE)
	{
		flags &= ~(FLV_TEXTBOX_HSCROLL | FLV_TEXTBOX_VSCROLL |
		FLV_TEXTBOX_WORD_WRAP | FLV_TEXTBOX_LINE_WRAP);
	}

	tb->flags = flags;

	if ((flags & FLV_TEXTBOX_HSCROLL) && !tb->hscroll)
	{
		tb->hscroll = flv_scrollbar_new(FLV_SCROLLBAR_HORIZONTAL, on_hscroll_change, tb);
	}
	if (!(flags & FLV_TEXTBOX_HSCROLL) && tb->hscroll)
	{
		flv_widget_destroy((flv_widget *)tb->hscroll);
		tb->hscroll = NULL;
	}

	if ((flags & FLV_TEXTBOX_VSCROLL) && !tb->vscroll)
	{
		tb->vscroll = flv_scrollbar_new(FLV_SCROLLBAR_VERTICAL, on_vscroll_change, tb);
	}
	if (!(flags & FLV_TEXTBOX_VSCROLL) && tb->vscroll)
	{
		flv_widget_destroy((flv_widget *)tb->vscroll);
		tb->vscroll = NULL;
	}
}

/*
 * flv_textbox_set_caret - Change the cursor character.
 */
void flv_textbox_set_caret(flv_textbox *tb, unsigned caret)
{
	if (tb) tb->caret_char = caret;
}

/*
 * flv_textbox_insert - Insert a UTF-8 string at the current cursor position.
 *
 * This function updates the cursor position and recalculates the scroll
 * offset automatically, keeping the viewport synchronized.
 *
 * Note: This function does NOT trigger on_before_insert. That hook is
 * only invoked for raw keyboard input to allow interception.
 */
void flv_textbox_insert(flv_textbox *tb, const char *utf8_text)
{
	if (!tb || !utf8_text || !*utf8_text) return;

	int bytes = (int)strlen(utf8_text);
	if (bytes <= 0) return;

	if (tb->len + bytes >= tb->cap)
	{
		int new_cap = tb->cap ? tb->cap * 2 : 64;
		while (new_cap < tb->len + bytes + 1) new_cap *= 2;
		char *tmp = realloc(tb->buffer, new_cap);
		if (!tmp) return;
		tb->buffer = tmp;
		tb->cap = new_cap;
	}

	memmove(&tb->buffer[tb->cursor_pos + bytes], &tb->buffer[tb->cursor_pos],
			tb->len - tb->cursor_pos + 1);
	memcpy(&tb->buffer[tb->cursor_pos], utf8_text, bytes);
	tb->cursor_pos += bytes;
	tb->len += bytes;

	flv_textbox_ensure_visible(tb);
	flv_widget_emit_content_change(&tb->base);
}

/*
 * flv_textbox_delete_back - Delete `count` codepoints before the cursor.
 *
 * Moves backwards using flv_utf8_prev to respect UTF-8 boundaries.
 * This function updates the cursor position and recalculates scrolling.
 */
void flv_textbox_delete_back(flv_textbox *tb, int count)
{
	if (!tb || tb->cursor_pos <= 0) return;

	while (count-- > 0 && tb->cursor_pos > 0)
	{
		int prev = flv_utf8_prev(tb->buffer, tb->cursor_pos);
		int bytes = tb->cursor_pos - prev;

		memmove(&tb->buffer[prev], &tb->buffer[tb->cursor_pos], tb->len - tb->cursor_pos + 1);
		tb->cursor_pos -= bytes;
		tb->len -= bytes;
	}

	flv_textbox_ensure_visible(tb);
	flv_widget_emit_content_change(&tb->base);
}

/*
 * flv_textbox_set_on_before_insert - Register a callback to intercept
 * character insertions coming from the keyboard.
 *
 * Passing NULL removes the interceptor.
 */
void flv_textbox_set_on_before_insert(flv_textbox *tb,
									  flv_textbox_insert_fn cb, void *user)
{
	if (!tb) return;
	tb->on_before_insert      = cb;
	tb->on_before_insert_user = user;
}

/*
 * flv_textbox_set_mask_char - Set the mask character for password
 * display.
 *
 * When cp is non-zero, every visible character is drawn as cp
 * instead of the real one. When cp is 0, masking is disabled and
 * the real text is shown (show-password). The buffer is never
 * modified; masking is purely a draw-time replacement.
 *
 * cp should be a single-cell-width codepoint (see textbox.h for
 * the width caveat around U+2022).
 *
 * Note: masking is orthogonal to validation. Setting mask_char
 * alone does not enable the password-strength check; that check is
 * driven by input_type == FLV_TEXTBOX_TYPE_PASSWORD. To keep the
 * mask but disable the check, use TYPE_TEXT + mask_char. To keep
 * the check but disable the mask, use TYPE_PASSWORD + mask_char 0.
 */
void flv_textbox_set_mask_char(flv_textbox *tb, unsigned cp)
{
	if (!tb) return;
	tb->mask_char = cp;
}

/*
 * flv_textbox_get_mask_char - Return the current mask codepoint, or 0.
 */
unsigned flv_textbox_get_mask_char(const flv_textbox *tb)
{
	return tb ? tb->mask_char : 0;
}

/* ---------- Validation helpers ---------- */

static int textbox_is_valid_email(const char *s)
{
	if (!s || !*s) return 0;

	const char *at = strchr(s, '@');
	if (!at || at == s) return 0;          /* no '@' or empty local part */
	if (strchr(at + 1, '@')) return 0;     /* more than one '@'          */
	if (at[1] == '\0') return 0;           /* empty domain               */
	if (!strchr(at + 1, '.')) return 0;    /* no dot in domain           */

	for (const char *p = s; *p; p++)
	if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') return 0;

	return 1;
}

static int textbox_is_valid_url(const char *s)
{
	if (!s || !*s) return 0;

	/* Basic: scheme://host */
	const char *sep = strstr(s, "://");
	if (!sep || sep == s) return 0;
	if (sep[3] == '\0') return 0;

	for (const char *p = s; *p; p++)
		if (*p == ' ' || *p == '\t') return 0;

	return 1;
}

static int textbox_parse_number(const char *s, double *out)
{
	if (!s || !*s) return 0;

	char *end;
	errno = 0;
	double v = strtod(s, &end);
	if (end == s || *end != '\0') return 0;
	if (errno == ERANGE) return 0;

	*out = v;
	return 1;
}

/*
 * textbox_is_valid_password_secure - Basic password strength check.
 *
 * Requires at least 8 codepoints and the presence of at least one
 * uppercase letter, one lowercase letter, one digit and one
 * non-alphanumeric character. Uses ASCII classification for the
 * letter/digit checks, which is intentional: password policies are
 * about the *characters* the user has to type, not about Unicode
 * properties. A non-ASCII character (e.g. 'ñ', 'я', '€') counts
 * toward the "special" bucket, which is the behavior users expect
 * from password meters in practice.
 *
 * This is a *default* policy, not a replacement for a real strength
 * estimator (zxcvbn, etc.). Applications that need stricter rules,
 * a banned-word list, or a zxcvbn-style entropy score should plug
 * a validator callback via flv_textbox_set_validator() and ignore
 * the FLV_TEXTBOX_TYPE_PASSWORD built-in check.
 *
 * Returns 1 if the password meets the baseline, 0 otherwise.
 */
static int textbox_is_valid_password_secure(const char *s)
{
	if (!s || !*s) return 0;

	int cps = flv_utf8_strlen(s);
	if (cps < 8) return 0;

	int has_upper = 0, has_lower = 0, has_digit = 0, has_special = 0;
	const char *p = s;
	while (*p)
	{
		unsigned cp = flv_utf8_decode_next(&p);

		if      (cp >= 'A' && cp <= 'Z') has_upper   = 1;
		else if (cp >= 'a' && cp <= 'z') has_lower   = 1;
		else if (cp >= '0' && cp <= '9') has_digit   = 1;
		else                             has_special = 1;
	}

	return has_upper && has_lower && has_digit && has_special;
}

/*
 * flv_textbox_set_input_type - Set the semantic input type.
 *
 * The type affects validation (see flv_textbox_check_validity) and,
 * for FLV_TEXTBOX_TYPE_PASSWORD, the default mask character.
 *
 * Switching to PASSWORD sets mask_char to '*' (matching <input
 * type="password">). Switching to any other type clears mask_char
 * to 0. To use a custom mask or to implement a show-password
 * toggle, call flv_textbox_set_mask_char() AFTER this function.
 *
 * See textbox.h for the full contract.
 */
void flv_textbox_set_input_type(flv_textbox *tb, flv_textbox_input_type type)
{
	if (!tb) return;
	tb->input_type = type;

	/* Password fields mask the display by default. Any other type
	 * shows the real characters. The user can override the mask
	 * (or disable it) afterwards via flv_textbox_set_mask_char. */
	tb->mask_char = (type == FLV_TEXTBOX_TYPE_PASSWORD) ? '*' : 0;
}

/* ---------- Validation rules ---------- */

/*
 * flv_textbox_set_required - Mark the field as required.
 *
 * Mirrors the HTML5 `required` attribute: if the buffer is empty
 * when flv_textbox_check_validity() runs, it sets value_missing.
 * Passing 0 clears the requirement.
 */
void flv_textbox_set_required(flv_textbox *tb, int required)
{
	if (!tb) return;
	tb->required = required ? 1 : 0;
}

/*
 * flv_textbox_set_minlength - Set the minimum length in codepoints.
 *
 * Mirrors the HTML5 `minlength` attribute. The check counts
 * codepoints (flv_utf8_strlen), not bytes, so a UTF-8 string of
 * 'ñññ' is 3, not 6. Zero disables the check.
 */
void flv_textbox_set_minlength(flv_textbox *tb, int minlength)
{
	if (!tb) return;
	tb->minlength = minlength > 0 ? minlength : 0;
}

/*
 * flv_textbox_set_maxlength - Set the maximum length in codepoints.
 *
 * Mirrors the HTML5 `maxlength` attribute. Same codepoint semantics
 * as minlength. Zero disables the check. Note: this is a
 * validation-only limit; the textbox still accepts input past the
 * limit, and check_validity reports too_long afterwards. To hard-cap
 * input at the keystroke level, use an on_before_insert interceptor
 * that rejects characters once flv_utf8_strlen(buffer) >= maxlength.
 */
void flv_textbox_set_maxlength(flv_textbox *tb, int maxlength)
{
	if (!tb) return;
	tb->maxlength = maxlength > 0 ? maxlength : 0;
}

/*
 * flv_textbox_set_numeric_range - Set min/max/step for numeric input.
 *
 * Only meaningful when input_type is FLV_TEXTBOX_TYPE_NUMBER. The
 * buffer is parsed with strtod; if parsing fails, check_validity
 * reports bad_input. Otherwise it checks range and (if step > 0)
 * step alignment, mirroring HTML5's min/max/step attributes for
 * <input type="number">.
 *
 * Passing step = 0 disables the step check.
 */
void flv_textbox_set_numeric_range(flv_textbox *tb, int min, int max, int step)
{
	if (!tb) return;
	tb->has_numeric_range = 1;
	tb->num_min  = min;
	tb->num_max  = max;
	tb->num_step = step;
}

void flv_textbox_set_pattern(flv_textbox *tb, const flv_regex *re)
{
	if (!tb) return;
	/* Borrowed: caller compiles and keeps alive. Do NOT regfree. */
	tb->pattern = re;
}


/*
 * flv_textbox_set_pattern_str - Compile and store a pattern (owned).
 *
 * Compiles `pattern_str` with flv_regex_compile(), replaces any
 * previously owned pattern, and stores the new one. A borrowed
 * pattern set via flv_textbox_set_pattern() is untouched (the
 * caller owns it; the textbox does not free it).
 *
 * Passing NULL clears the owned pattern.
 *
 * Returns:
 *   FLV_OK               pattern compiled and stored (or cleared)
 *   FLV_INVALID_ARG      tb is NULL, or the pattern is invalid
 *                        (details go to a diagnostic buffer inside
 *                        the regex backend; the textbox API does
 *                        not surface them)
 *   FLV_NOT_SUPPORTED    this build has no regex backend
 *                        (flv_regex_supported() == 0). Callers
 *                        should fall back to a validator callback
 *                        or surface a clear error to the user.
 */
flv_error flv_textbox_set_pattern_str(flv_textbox *tb, const char *pattern_str)
{
	if (!tb) return FLV_INVALID_ARG;

	/* Release any previously owned pattern before replacing it.
	 * A borrowed tb->pattern is NOT touched: the caller owns it. */
	if (tb->owned_pattern)
	{
		flv_regex_free(tb->owned_pattern);
		tb->owned_pattern = NULL;
	}

	if (!pattern_str) return FLV_OK;   /* cleared */

	/*
	 * Detect the no-backend build early: flv_regex_compile() would
	 * just return NULL and the caller would get FLV_INVALID_ARG
	 * thinking their pattern was invalid. Returning FLV_NOT_SUPPORTED
	 * makes the failure mode unambiguous.
	 */
	if (!flv_regex_supported()) return FLV_NOT_SUPPORTED;

	char errbuf[128];
	tb->owned_pattern = flv_regex_compile(pattern_str, 0,
										  errbuf, sizeof(errbuf));
	if (!tb->owned_pattern) return FLV_INVALID_ARG;

	return FLV_OK;
}

void flv_textbox_set_validator(flv_textbox *tb,
							   flv_textbox_validator_fn fn, void *user)
{
	if (!tb) return;
	tb->validator = fn;
	tb->validator_user = user;
}

void flv_textbox_set_formnovalidate(flv_textbox *tb, int skip)
{
	if (!tb) return;
	tb->formnovalidate = skip ? 1 : 0;
}

/* ---------- Validity check ---------- */

/*
 * flv_textbox_check_validity - Run all configured rules.
 *
 * Returns a flv_validity_result with every failed flag set and
 * `valid` recomputed from them. Does NOT paint anything: the
 * caller decides how to present the error (red border, message
 * widget, status line), matching the HTML/CSS split between
 * ValidityState (state) and :invalid (style).
 *
 * Check order (mirrors HTML5):
 *   1. Empty + required   -> value_missing, stop.
 *   2. Empty + optional   -> skip format/length, still run the
 *                            validator (so the app can reject empty
 *                            values itself).
 *   3. Length             -> too_short / too_long, in codepoints.
 *   4. input_type         -> type_mismatch / bad_input / range_* /
 *                            step_mismatch, depending on type.
 *   5. pattern            -> pattern_mismatch (only if a pattern
 *                            is set; no-op in FLV_USE_PCRE2=OFF
 *                            builds, where the pattern never
 *                            compiled and owned_pattern stays NULL).
 *   6. validator          -> custom_error, only if steps 1-5 pass.
 *
 * The recomputation of `valid` from the individual flags means a
 * caller that constructs a flv_validity_result by hand cannot
 * desynchronize it from the failure bits.
 */
flv_validity_result flv_textbox_check_validity(flv_textbox *tb)
{
	flv_validity_result r;
	flv_validity_clear(&r);
	if (!tb) return r;

	const char *text = tb->buffer ? tb->buffer : "";
	int is_empty = (tb->len == 0);

	/* Empty + required: stop here */
	if (tb->required && is_empty)
	{
		r.value_missing = 1;
		r.valid = 0;
		return r;
	}

	/* Empty + optional: HTML5 skips the other checks. Custom validator
	 * still runs so the app can reject empty. */
	if (is_empty)
	{
		if (tb->validator)
		{
			const char *msg = NULL;
			if (tb->validator(tb, text, &msg, tb->validator_user) != FLV_OK)
			{
				r.custom_error = 1;
				r.valid = 0;
			}
		}
		return r;
	}

	/* Length: codepoints, matching HTML5 spec */
	int cps = flv_utf8_strlen(text);
	if (tb->minlength > 0 && cps < tb->minlength) r.too_short = 1;
	if (tb->maxlength > 0 && cps > tb->maxlength) r.too_long = 1;

	/* Type-specific */
	switch (tb->input_type)
	{
		case FLV_TEXTBOX_TYPE_EMAIL:
			if (!textbox_is_valid_email(text)) r.type_mismatch = 1;
			break;
		case FLV_TEXTBOX_TYPE_URL:
			if (!textbox_is_valid_url(text)) r.type_mismatch = 1;
			break;
		case FLV_TEXTBOX_TYPE_NUMBER:
		{
			double v;
			if (!textbox_parse_number(text, &v))
			{
				r.bad_input = 1;
			}
			else if (tb->has_numeric_range)
			{
				if (v < tb->num_min) r.range_underflow = 1;
				if (v > tb->num_max) r.range_overflow = 1;
				if (tb->num_step > 0)
				{
					double diff = v - tb->num_min;
					long long steps = (long long)(diff / tb->num_step + 0.5);
					double check = tb->num_min + steps * tb->num_step;
					double delta = v - check;
					if (delta < 0) delta = -delta;
					if (delta > 1e-6) r.step_mismatch = 1;
				}
			}
			break;
		}
		case FLV_TEXTBOX_TYPE_TEXT:  /* Do nothing */
			break;
		case FLV_TEXTBOX_TYPE_PASSWORD:
			if (!textbox_is_valid_password_secure(text)) r.type_mismatch = 1;
			break;
		default:
			break;
	}

	/* Pattern: borrowed wins over owned */
	const flv_regex *re = tb->pattern;
	if (!re) re = tb->owned_pattern;
	if (re && flv_regex_match(re, text) != 0)
	{
		r.pattern_mismatch = 1;
	}

	/* Custom validator: only if built-in checks passed (like HTML5
	 * setCustomValidity semantics) */
	if (!r.value_missing && !r.type_mismatch && !r.pattern_mismatch &&
		!r.too_long && !r.too_short && !r.range_underflow &&
		!r.range_overflow && !r.step_mismatch && !r.bad_input &&
		tb->validator)
	{
		const char *msg = NULL;
		if (tb->validator(tb, text, &msg, tb->validator_user) != FLV_OK)
		{
			r.custom_error = 1;
		}
	}

	/* Recompute `valid` from all flags (flv_validity_clear set it to 1) */
	r.valid = !(r.value_missing || r.type_mismatch || r.pattern_mismatch ||
		r.too_long || r.too_short || r.range_underflow || r.range_overflow ||
		r.step_mismatch || r.bad_input || r.custom_error);

	return r;
}
