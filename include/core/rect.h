#ifndef TUI_RECT_H
#define TUI_RECT_H

/*
 * tui/rect.h - Integer rectangle used to describe widget geometry.
 *
 * A rect is expressed in terminal cells: x and y are the top-left
 * corner (0-based, absolute screen coordinates), w and h are the size
 * in cells. Negative w or h are invalid and treated as zero by the
 * drawing helpers.
 *
 * Rects are passed by value: they are 16 bytes, trivially copyable,
 * and copy is cheaper than pointer indirection at this size.
 */

typedef struct {
	int x;
	int y;
	int w;
	int h;
} tui_rect;

/* Construct a rect. Returns a zero-size rect if w or h are negative. */
static inline tui_rect tui_rect_make(int x, int y, int w, int h)
{
	tui_rect r;
	r.x = x;
	r.y = y;
	r.w = w > 0 ? w : 0;
	r.h = h > 0 ? h : 0;
	return r;
}

/* Shrink `r` by `n` cells on every side. Clamps to zero. */
static inline tui_rect tui_rect_inset(tui_rect r, int n)
{
	r.x += n;
	r.y += n;
	r.w -= 2 * n;
	r.h -= 2 * n;
	if (r.w < 0) r.w = 0;
	if (r.h < 0) r.h = 0;
	return r;
}

/* True if (px, py) falls inside `r`. */
static inline int tui_rect_contains(tui_rect r, int px, int py)
{
	return px >= r.x && px < r.x + r.w &&
		py >= r.y && py < r.y + r.h;
}

/* Intersection of two rects. Returns a zero-size rect if disjoint. */
static inline tui_rect tui_rect_intersect(tui_rect a, tui_rect b)
{
	int x0 = a.x > b.x ? a.x : b.x;
	int y0 = a.y > b.y ? a.y : b.y;
	int x1 = (a.x + a.w) < (b.x + b.w) ? (a.x + a.w) : (b.x + b.w);
	int y1 = (a.y + a.h) < (b.y + b.h) ? (a.y + a.h) : (b.y + b.h);
	return tui_rect_make(x0, y0, x1 - x0, y1 - y0);
}

#endif /* TUI_RECT_H */
