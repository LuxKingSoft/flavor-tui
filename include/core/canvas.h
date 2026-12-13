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
 *   Every write is clipped against the canvas clip, which is a pair
 *   of rects (one per axis). For almost every widget, both rects are
 *   identical; the per-axis distinction exists so a container can
 *   clip only the scrolled axis of an AUTO/SCROLL layout while
 *   leaving the other axis free (VISIBLE overflow).
 *
 * Coordinate system:
 *   All coordinates are absolute screen coordinates. A widget that
 *   wants to draw at its own local (0, 0) must add its rect.x/rect.y
 *   itself before calling a canvas function.
 *
 * Backend ownership:
 *   The canvas is an opaque handle created by the backend and handed
 *   to widgets. Widgets must never free it; only the backend does,
 *   via flv_backend_canvas_free() or its equivalent.
 */

/*
 * flv_clip - Per-axis clipping rectangle for a canvas.
 *
 * Two independent flv_rect values, one per screen axis. A write at
 * (x, y) is allowed only if x falls inside `x` AND y falls inside `y`.
 * The two rects are almost always identical; they differ only when a
 * container wants to clip one axis (e.g. a scrolled layout clips Y to
 * its viewport) while leaving the other axis free (VISIBLE overflow).
 *
 * Containers save/restore a full flv_clip around a child draw:
 *
 *     flv_clip old  = flv_canvas_get_clip(c);
 *     flv_clip mine = flv_rect_clip(...);   // or build manually
 *     flv_canvas_set_clip(c, mine);
 *     flv_widget_draw(child, c);
 *     flv_canvas_set_clip(c, old);
 *
 * `flv_rect_intersect` operates per-axis, so the usual "clip to
 * parent" math becomes two calls: intersect(old.x, box_x) and
 * intersect(old.y, box_y).
 */
typedef struct {
	flv_rect x;
	flv_rect y;
} flv_clip;

/*
 * flv_clip_intersects_rect - True if `r` overlaps BOTH axes of `clip`.
 *
 * Visibility test for containers: "would drawing this child produce
 * any visible cell under the current clip?" A rect that only overlaps
 * in X but not in Y contributes zero visible cells, so both axes are
 * required.
 *
 * Used by layout_draw (and any other container that wants to skip a
 * child draw when the child is entirely clipped).
 */
static inline int flv_clip_intersects_rect(flv_clip clip, flv_rect r)
{
	return r.x + r.w > clip.x.x && r.x < clip.x.x + clip.x.w \
		&& r.y + r.h > clip.y.y && r.y < clip.y.y + clip.y.h;
}

typedef struct flv_canvas flv_canvas;

/*
 * flv_canvas_get_clip - Return the current clip.
 *
 * Symmetric counterpart of flv_canvas_set_clip. Save the result
 * before temporarily tightening the clip, and pass it back to
 * flv_canvas_set_clip to restore the previous state.
 */
flv_clip flv_canvas_get_clip(const flv_canvas *c);

/*
 * flv_canvas_set_clip - Replace the current clip with `clip`.
 *
 * Every subsequent flv_canvas_put() / text() / fill() / hline() /
 * vline() is clipped by BOTH rects. Pass the value obtained from
 * flv_canvas_get_clip() to restore.
 */
void flv_canvas_set_clip(flv_canvas *c, flv_clip clip);

/*
 * flv_canvas_set_clip_uniform - Set both axes to the same rect.
 *
 * Convenience for the common "clip the whole widget to a slot"
 * case, where the per-axis distinction does not apply. Equivalent
 * to:
 *
 *     flv_canvas_set_clip(c, (flv_clip){ r, r });
 *
 * The name makes the collapsing explicit so it cannot be confused
 * with the per-axis setter.
 */
void flv_canvas_set_clip_uniform(flv_canvas *c, flv_rect r);

/*
 * flv_canvas_new - Allocate a new canvas with the given dimensions.
 *
 * This is the public way to create a drawing surface. The user should
 * obtain the dimensions from flv_get_size() and pass them here.
 */
flv_canvas *flv_canvas_new(int width, int height);

/*
 * flv_canvas_free - Release a canvas created with flv_canvas_new().
 */
void flv_canvas_free(flv_canvas *c);

/*
 * flv_canvas_put - Write a single codepoint at (x, y) with style `s`.
 *
 * The write is per-axis clip. Returns FLV_OK on success, FLV_INVALID_ARG
 * if `c` is NULL or `codepoint` is 0.
 *
 * Codepoint 0 is reserved (it is the C string terminator) and is not
 * a valid Unicode scalar value, so callers must never pass it.
 */
flv_error flv_canvas_put(flv_canvas *c, int x, int y,
						 unsigned codepoint, flv_style s);

/*
 * flv_canvas_text - Write a NUL-terminated UTF-8 string at (x, y).
 *
 * Advances horizontally by one cell per decoded codepoint. Stops at
 * the canvas edge or at the string terminator, whichever comes first.
 *
 * Returns the number of cells written. Note that this may be less than
 * the number of codepoints in the string if the string was clipped.
 */
int flv_canvas_text(flv_canvas *c, int x, int y,
					const char *utf8, flv_style s);

/*
 * flv_canvas_fill - Fill a rect with `codepoint` and style `s`.
 *
 * Use ' ' (space) to clear an area. Clipped against the canvas.
 * Cheap enough for full-widget backgrounds; the backend batches cells
 * internally where possible.
 */
void flv_canvas_fill(flv_canvas *c, flv_rect r,
					 unsigned codepoint, flv_style s);

/*
 * flv_canvas_hline / flv_canvas_vline - Draw a horizontal or vertical
 * run of cells using `codepoint`. Clipped. Convenience wrappers around
 * flv_canvas_put(); useful for borders, separators, and progress bars.
 */
void flv_canvas_hline(flv_canvas *c, int x, int y, int len,
					  unsigned codepoint, flv_style s);
void flv_canvas_vline(flv_canvas *c, int x, int y, int len,
					  unsigned codepoint, flv_style s);

#endif /* FLAVOR_CANVAS_H */
