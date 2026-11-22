#include "../../include/core/canvas.h"
#include "canvas_private.h"
#include "core/utf8.h"
#include <stdlib.h>
#include <string.h>

/*
 * canvas.c - Implementation of the memory-based drawing surface.
 *
 * The canvas is a 2D grid of cells. Each cell holds a Unicode codepoint
 * and a visual style (colors, attributes). To improve memory locality and
 * simplify allocation, the 2D grid is stored as a flat 1D array.
 *
 * Coordinate mapping:
 *   index = y * width + x
 *
 * This mapping is crucial for performance. Iterating row by row ensures
 * sequential memory access, which is highly cache-friendly.
 */

/*
 * flv_canvas_new - Allocate and initialize a new canvas.
 *
 * Allocates the canvas struct and the flat array of cells.
 * The cells are initialized to zero (which is handled by calloc),
 * meaning they start with codepoint 0 and a default style.
 */
flv_canvas *flv_canvas_new(int w, int h)
{
	flv_canvas *c = malloc(sizeof(*c));
	if (!c) return NULL;
	c->rect = flv_rect_make(0, 0, w, h);
	c->width = w;
	c->height = h;
	/*
	 * Allocate the flat array of cells.
	 * calloc is used to zero-initialize the memory.
	 */
	c->cells = calloc(w * h, sizeof(flv_cell));
	if (!c->cells)
	{
		free(c);
		return NULL;
	}
	return c;
}

/*
 * flv_canvas_free - Release the canvas and its internal buffer.
 */
void flv_canvas_free(flv_canvas *c)
{
	if (!c) return;
	free(c->cells);
	free(c);
}

/*
 * flv_canvas_rect - Return the current clipping rectangle.
 */
flv_rect flv_canvas_rect(const flv_canvas *c)
{
	return c->rect;
}

/*
 * flv_canvas_set_rect - Update the clipping rectangle.
 *
 * Used by containers (like layout or form) to restrict a child's drawing
 * area to its assigned slot, preventing visual overflow.
 */
void flv_canvas_set_rect(flv_canvas *c, flv_rect r)
{
	if (c) c->rect = r;
}

/*
 * flv_canvas_put - Draw a single codepoint with a style.
 *
 * Bounds checking (clipping):
 *   The function checks if the coordinates fall inside `c->rect`. If not,
 *   the write is silently ignored. This guarantees that widgets can draw
 *   without worrying about spilling over into neighboring widgets.
 *
 * Flat array indexing:
 *   Converts the (x, y) pair to a 1D index to access the correct cell.
 */
flv_error flv_canvas_put(flv_canvas *c, int x, int y, unsigned cp, flv_style s)
{
	if (!c || cp == 0) return FLV_INVALID_ARG;
	/* Clip against the current viewport */
	if (!flv_rect_contains(c->rect, x, y)) return FLV_OK;

	/* Map 2D coordinates to 1D index */
	int idx = y * c->width + x;
	/* Secondary bounds check (safety net against bad rects) */
	if (idx >= 0 && idx < c->width * c->height)
	{
		/*
		 * FLV_COLOR_TRANSPARENT means "do not touch the existing
		 * background". Resolve it here so the renderer never sees
		 * the sentinel and no other layer has to know about it.
		 *
		 * Note: fg and attrs are always taken from `s`; only bg is
		 * inherited. This lets a widget change text color and
		 * attributes while leaving the background untouched.
		 */
		if (s.bg == FLV_COLOR_TRANSPARENT)
			s.bg = c->cells[idx].style.bg;

		c->cells[idx].ch = cp;
		c->cells[idx].style = s;
	}
	return FLV_OK;
}

/*
 * flv_canvas_text - Draw a NUL-terminated UTF-8 string.
 *
 * UTF-8 Handling:
 *   The loop decodes one visual character (codepoint) at a time using
 *   flv_utf8_decode_next. This is essential because a single character
 *   can take up to 4 bytes, and we need to advance by 1 cell per character,
 *   not per byte.
 */
int flv_canvas_text(flv_canvas *c, int x, int y, const char *utf8, flv_style s)
{
	int col = 0;
	const char *p = utf8;
	while (*p)
	{
		unsigned cp = flv_utf8_decode_next(&p);
		if (cp == 0) break;
		flv_canvas_put(c, x + col, y, cp, s);
		col++;
	}
	return col;
}

/*
 * flv_canvas_fill - Fill a rectangular area with a single codepoint.
 *
 * Typically used with a space character (' ') to clear an area.
 * The nested loop iterates row by row (y, then x) to maintain
 * sequential memory access.
 */
void flv_canvas_fill(flv_canvas *c, flv_rect r, unsigned cp, flv_style s)
{
	for (int y = r.y; y < r.y + r.h; y++)
		for (int x = r.x; x < r.x + r.w; x++)
			flv_canvas_put(c, x, y, cp, s);
}

/*
 * flv_canvas_hline - Draw a horizontal line.
 */
void flv_canvas_hline(flv_canvas *c, int x, int y, int len, unsigned cp, flv_style s)
{
	for (int i = 0; i < len; i++)
		flv_canvas_put(c, x + i, y, cp, s);
}

/*
 * flv_canvas_vline - Draw a vertical line.
 */
void flv_canvas_vline(flv_canvas *c, int x, int y, int len, unsigned cp, flv_style s)
{
	for (int i = 0; i < len; i++)
		flv_canvas_put(c, x, y + i, cp, s);
}
