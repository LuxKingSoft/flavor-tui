#ifndef FLAVOR_CANVAS_H
#define FLAVOR_CANVAS_H

#include "rect.h"
#include "attr.h"
#include "error.h"

/*
 * core/canvas.h - Drawing surface abstraction.
 *
 * A canvas represents a rectangular area of the terminal where a
 * widget is allowed to draw. Widgets never call ncurses directly;
 * they receive a canvas and use these functions. This decouples the
 * widget layer from the rendering backend and makes it possible to
 * substitute a headless backend for testing.
 *
 * Clipping:
 *   Every write is clipped against the canvas rect. Widgets may
 *   therefore draw "outside" their visual area without corrupting
 *   neighboring widgets, which is essential when composing overlapping
 *   or nested widgets.
 *
 * Coordinate system:
 *   All coordinates are absolute screen coordinates. A widget that
 *   wants to draw at its own local (0, 0) must add its rect.x/rect.y
 *   itself before calling a canvas function.
 *
 * Backend ownership:
 *   The canvas is an opaque handle created by the backend and handed
 *   to widgets. Widgets must never free it; only the backend does,
 *   via tui_backend_canvas_free() or its equivalent.
 */

typedef struct tui_canvas tui_canvas;

/*
 * tui_canvas_rect - Return the area of this canvas, in screen cells.
 */
tui_rect tui_canvas_rect(const tui_canvas *c);

/*
 * tui_canvas_put - Write a single codepoint at (x, y) with style `s`.
 *
 * The write is clipped against the canvas rect. Returns FLV_OK on
 * success, FLV_INVALID_ARG if `c` is NULL or `codepoint` is 0.
 *
 * Codepoint 0 is reserved (it is the C string terminator) and is not
 * a valid Unicode scalar value, so callers must never pass it.
 */
flavor_error tui_canvas_put(tui_canvas *c, int x, int y,
							unsigned codepoint, tui_style s);

/*
 * tui_canvas_text - Write a NUL-terminated UTF-8 string at (x, y).
 *
 * Advances horizontally by one cell per decoded codepoint. Stops at
 * the canvas edge or at the string terminator, whichever comes first.
 *
 * Returns the number of cells written. Note that this may be less than
 * the number of codepoints in the string if the string was clipped.
 */
int tui_canvas_text(tui_canvas *c, int x, int y,
					const char *utf8, tui_style s);

/*
 * tui_canvas_fill - Fill a rect with `codepoint` and style `s`.
 *
 * Use ' ' (space) to clear an area. Clipped against the canvas.
 * Cheap enough for full-widget backgrounds; the backend batches cells
 * internally where possible.
 */
void tui_canvas_fill(tui_canvas *c, tui_rect r,
					 unsigned codepoint, tui_style s);

/*
 * tui_canvas_hline / tui_canvas_vline - Draw a horizontal or vertical
 * run of cells using `codepoint`. Clipped. Convenience wrappers around
 * tui_canvas_put(); useful for borders, separators, and progress bars.
 */
void tui_canvas_hline(tui_canvas *c, int x, int y, int len,
					  unsigned codepoint, tui_style s);
void tui_canvas_vline(tui_canvas *c, int x, int y, int len,
					  unsigned codepoint, tui_style s);

#endif /* FLAVOR_CANVAS_H */
