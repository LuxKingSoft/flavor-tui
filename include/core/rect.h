#ifndef FLAVOR_RECT_H
#define FLAVOR_RECT_H

/*
 * core/rect.h - Integer rectangle used to describe widget geometry.
 *
 * A rect is expressed in terminal cells:
 *   x, y : top-left corner, in absolute screen coordinates (0-based)
 *   w, h : size in cells. Negative values are clamped to zero by the
 *          helpers below.
 *
 * Why pass by value:
 *   A rect is 16 bytes, trivially copyable, and smaller than a pointer
 *   plus the cost of indirection. Passing by value is both faster and
 *   easier to reason about (no aliasing, no lifetime concerns).
 *
 * Coordinate system:
 *   All coordinates are absolute (relative to the top-left of the
 *   terminal), not relative to the parent widget. Widgets that want
 *   to draw relative to their own origin must add their rect.x/rect.y
 *   themselves. This keeps the contract simple: a single, flat
 *   coordinate space shared by every widget and the canvas.
 */

/*
 * flv_rect - A rectangle defined by its top-left corner and size.
 */
typedef struct {
	int x;   /* X coordinate of the top-left corner */
	int y;   /* Y coordinate of the top-left corner */
	int w;   /* Width in cells (non-negative)       */
	int h;   /* Height in cells (non-negative)      */
} flv_rect;

/*
 * flv_rect_make - Construct a rect.
 * Negative w or h are clamped to zero. Does not affect x or y.
 */
static inline flv_rect flv_rect_make(int x, int y, int w, int h)
{
	flv_rect r;
	r.x = x;
	r.y = y;
	r.w = w > 0 ? w : 0;
	r.h = h > 0 ? h : 0;
	return r;
}

/*
 * flv_rect_inset - Shrink `r` by `n` cells on every side.
 *
 * Useful for computing a content rect from a framed rect, or for
 * padding. Clamps to zero size if the inset exceeds the rect.
 */
static inline flv_rect flv_rect_inset(flv_rect r, int n)
{
	r.x += n;
	r.y += n;
	r.w -= 2 * n;
	r.h -= 2 * n;
	if (r.w < 0) r.w = 0;
	if (r.h < 0) r.h = 0;
	return r;
}

/*
 * flv_rect_contains - True if (px, py) falls inside `r`.
 *
 * Half-open interval on both axes: the left and top edges are inside,
 * the right and bottom edges are outside. This matches the usual
 * convention for cell grids and avoids double-counting at boundaries.
 */
static inline int flv_rect_contains(flv_rect r, int px, int py)
{
	return px >= r.x && px < r.x + r.w &&
	py >= r.y && py < r.y + r.h;
}

/*
 * flv_rect_intersect - Intersection of two rects.
 * Returns a zero-size rect if the rects are disjoint.
 */
static inline flv_rect flv_rect_intersect(flv_rect a, flv_rect b)
{
	int x0 = a.x > b.x ? a.x : b.x;
	int y0 = a.y > b.y ? a.y : b.y;
	int x1 = (a.x + a.w) < (b.x + b.w) ? (a.x + a.w) : (b.x + b.w);
	int y1 = (a.y + a.h) < (b.y + b.h) ? (a.y + a.h) : (b.y + b.h);
	return flv_rect_make(x0, y0, x1 - x0, y1 - y0);
}

#endif /* FLAVOR_RECT_H */
