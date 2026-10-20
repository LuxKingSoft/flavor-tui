#ifndef TUI_CANVAS_H
#define TUI_CANVAS_H

#include "rect.h"
#include "attr.h"
#include "error.h"

/*
 * tui/canvas.h - Drawing surface abstraction.
 *
 * A canvas represents a rectangular area of the terminal where a
 * widget is allowed to draw. Widgets never call ncurses directly;
 * they receive a canvas and use these functions. This decouples the
 * widget layer from the rendering backend, and lets us substitute a
 * headless backend in tests.
 *
 * Clipping:
 *   Every write is clipped against the canvas rect. Widgets can
 *   therefore draw "outside" their area without corrupting neighbours,
 *   which is essential when composing overlapping widgets.
 *
 * Backend ownership:
 *   The canvas holds an opaque pointer to the backend state. It is
 *   created by the backend (ncurses or headless) and handed to widgets.
 *   Widgets must never free it.
 */

typedef struct tui_canvas tui_canvas;

/*
 * tui_canvas_rect - The area of this canvas, in screen cells.
 */
tui_rect tui_canvas_rect(const tui_canvas *c);

/*
 * tui_canvas_put - Write a single codepoint at (x, y) with style `s`.
 *
 * Coordinates are absolute screen coordinates, not canvas-relative.
 * The write is clipped. Returns ERR_OK on success, ERR_INVALID_ARG if
 * the codepoint is invalid (0 or outside Unicode range).
 */
flavor_error tui_canvas_put(tui_canvas *c, int x, int y,
						unsigned codepoint, tui_style s);

/*
 * tui_canvas_text - Write a NUL-terminated UTF-8 string at (x, y).
 *
 * Advances horizontally by one cell per decoded codepoint. Stops at
 * the canvas edge or at the string NUL, whichever comes first.
 * Returns the number of cells written.
 */
int tui_canvas_text(tui_canvas *c, int x, int y,
					const char *utf8, tui_style s);

/*
 * tui_canvas_fill - Fill a rect with `codepoint` and style `s`.
 *
 * Use ' ' (space) to clear an area. Clipped against the canvas.
 */
void tui_canvas_fill(tui_canvas *c, tui_rect r,
					 unsigned codepoint, tui_style s);

/*
 * tui_canvas_hline / vline - Draw a run of cells using `codepoint`.
 * Clipped. Useful for borders and separators.
 */
void tui_canvas_hline(tui_canvas *c, int x, int y, int len,
					  unsigned codepoint, tui_style s);
void tui_canvas_vline(tui_canvas *c, int x, int y, int len,
					  unsigned codepoint, tui_style s);

#endif /* TUI_CANVAS_H */
