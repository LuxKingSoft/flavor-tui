#include "core/utf8.h"
#include "core/canvas.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/*  Color pair cache                                                   */
/* ------------------------------------------------------------------ */

/*
 * backend_ncurses.c - ncurses implementation of the canvas abstraction.
 *
 * This file contains the only code in the toolkit that calls ncurses
 * directly. It manages:
 *   - Color pair allocation and caching.
 *   - The opaque flv_canvas structure.
 *   - Low-level drawing primitives (put, text, fill, lines).
 *   - Mouse reporting setup and teardown.
 *
 * Widgets and higher-level code never include <ncurses.h>; they only
 * interact with the canvas API declared in core/canvas.h.
 */

/*
 * Why we need a cache:
 *   ncurses limits the number of color pairs to COLOR_PAIRS (usually
 *   256, but sometimes 64). We cannot call init_pair() every time a
 *   widget draws a cell; we would exhaust the available pairs in
 *   seconds.
 *
 * Solution:
 *   We allocate pairs lazily and remember them in a small hash-less
 *   cache. The first time a (fg, bg) combination is requested, we
 *   find a free pair slot, call init_pair(), and store the mapping.
 *   Subsequent requests return the cached pair instantly.
 *
 * Fallback:
 *   If the cache is full (or colors are disabled), we return pair 0
 *   (the terminal's default pair). The widget still draws correctly,
 *   just without the requested colors.
 */

#define PAIR_CACHE_MAX 256

/*
 * pair_slot - A single entry in the color pair cache.
 *
 * Members:
 *   fg   : foreground color index, or -1 for terminal default
 *   bg   : background color index, or -1 for terminal default
 *   pair : ncurses pair number (>= 1), or 0 if unused
 */
struct pair_slot {
	int   fg;
	int   bg;
	short pair;
};

static struct pair_slot g_cache[PAIR_CACHE_MAX];
static int              g_cache_count = 0;
static int              g_next_pair   = 1;
static int              g_colors_ok   = 0;

/*
 * flv_backend_init - Initialize colors and the internal pair cache.
 *
 * Must be called once after initscr() and before any widget draws.
 * Idempotent: subsequent calls are no-ops.
 *
 * Uses start_color() and use_default_colors() so that
 * FLV_COLOR_DEFAULT (-1) maps to the terminal's default fg/bg.
 */
void flv_backend_init(void)
{
	if (g_colors_ok) return;              /* idempotent */

		g_colors_ok = has_colors() ? 1 : 0;
	if (!g_colors_ok) return;

	start_color();
	use_default_colors();                 /* allows -1 as "default" */

	g_cache_count = 0;
	g_next_pair   = 1;
}

/*
 * flv_backend_shutdown - Release backend state.
 *
 * Resets the color cache and the colors-available flag. Does not
 * touch ncurses itself; the caller is still responsible for endwin().
 */
void flv_backend_shutdown(void)
{
	g_cache_count = 0;
	g_next_pair   = 1;
	g_colors_ok   = 0;
}

/*
 * pair_for - Translate a (fg, bg) style into an ncurses pair number.
 *
 * The linear scan is fine here because:
 *   1. PAIR_CACHE_MAX is small (256).
 *   2. Typical UIs use only a handful of distinct color pairs.
 *   3. The hot pairs are usually near the start of the array.
 *
 * Returns 0 if colors are disabled or the cache is full. Pair 0 is
 * the terminal's default pair and is always safe to use.
 */
static short pair_for(int fg, int bg)
{
	if (!g_colors_ok) return 0;

	int nfg = (fg == FLV_COLOR_DEFAULT) ? -1 : fg;
	int nbg = (bg == FLV_COLOR_DEFAULT) ? -1 : bg;

	for (int i = 0; i < g_cache_count; i++) {
		if (g_cache[i].fg == nfg && g_cache[i].bg == nbg)
			return g_cache[i].pair;
	}

	if (g_next_pair >= COLOR_PAIRS || g_cache_count >= PAIR_CACHE_MAX)
		return 0;

	short p = (short)g_next_pair;
	if (init_pair(p, (short)nfg, (short)nbg) == ERR)
		return 0;

	g_cache[g_cache_count].fg   = nfg;
	g_cache[g_cache_count].bg   = nbg;
	g_cache[g_cache_count].pair = p;
	g_cache_count++;
	g_next_pair++;
	return p;
}

/* ------------------------------------------------------------------ */
/*  Canvas state                                                       */
/* ------------------------------------------------------------------ */

/*
 * flv_canvas - Opaque handle representing a drawing surface.
 *
 * Members:
 *   win  : the ncurses WINDOW to draw into.
 *   rect : the clipping rectangle in absolute screen coordinates.
 *          Only cells inside this rect are drawn.
 */
struct flv_canvas {
	WINDOW  *win;
	flv_rect rect;
};

/* ------------------------------------------------------------------ */
/*  Low-level drawing                                                  */
/* ------------------------------------------------------------------ */

/*
 * canvas_put - Draw a single codepoint.
 *
 * Clipping logic:
 *   We check flv_rect_contains() before drawing. This is what makes
 *   the widget system safe: a widget can accidentally try to draw
 *   outside its rect and nothing bad happens.
 *
 * Why waddnwstr instead of waddch:
 *   waddch() only handles 8-bit characters. waddnwstr() handles wide
 *   characters (Unicode), which is mandatory for box-drawing and
 *   Nerd Font icons.
 */
static void canvas_put(flv_canvas *c, int x, int y,
					   unsigned cp, flv_style s)
{
	if (!flv_rect_contains(c->rect, x, y)) return;

	int attr = COLOR_PAIR(pair_for(s.fg, s.bg));
	if (s.attrs & FLV_ATTR_BOLD)      attr |= A_BOLD;
	if (s.attrs & FLV_ATTR_DIM)       attr |= A_DIM;
	if (s.attrs & FLV_ATTR_UNDERLINE) attr |= A_UNDERLINE;
	if (s.attrs & FLV_ATTR_REVERSE)   attr |= A_REVERSE;

	wchar_t wc = (wchar_t)cp;
	wattron(c->win, attr);
	mvwaddnwstr(c->win, y, x, &wc, 1);
	wattroff(c->win, attr);
}

/* ------------------------------------------------------------------ */
/*  Public canvas API                                                  */
/* ------------------------------------------------------------------ */

/*
 * flv_canvas_rect - Return the clipping area of this canvas.
 */
flv_rect flv_canvas_rect(const flv_canvas *c) { return c->rect; }

/*
 * flv_canvas_put - Write a single codepoint at (x, y) with style `s`.
 *
 * The write is clipped against the canvas rect. Returns FLV_OK on
 * success, FLV_INVALID_ARG if `c` is NULL or `cp` is 0.
 *
 * Codepoint 0 is reserved (it is the C string terminator) and is not
 * a valid Unicode scalar value, so callers must never pass it.
 */
flv_error flv_canvas_put(flv_canvas *c, int x, int y,
						 unsigned cp, flv_style s)
{
	if (!c || cp == 0) return FLV_INVALID_ARG;
	canvas_put(c, x, y, cp, s);
	return FLV_OK;
}

/*
 * flv_canvas_text - Draw a UTF-8 string.
 *
 * UTF-8 decoding logic:
 *   We do a manual decode because we need to advance by one cell per
 *   *character*, not per byte. A naive loop over bytes would draw
 *   garbage on UTF-8 sequences.
 *
 * Clipping logic:
 *   The check `if (x + col >= c->rect.x + c->rect.w) break;` stops
 *   drawing when the string reaches the right edge of the canvas.
 *   This is essential for widget text that might be wider than the
 *   allocated space.
 *
 * Returns the number of cells written.
 */
int flv_canvas_text(flv_canvas *c, int x, int y,
					const char *utf8, flv_style s)
{
	int col = 0;
	const char *p = utf8;
	while (*p) {
		unsigned cp = flv_utf8_decode_next(&p);
		if (cp == 0) break;
		if (x + col >= c->rect.x + c->rect.w) break;
		canvas_put(c, x + col, y, cp, s);
		col++;
	}
	return col;
}

/*
 * flv_canvas_fill - Fill a rect with `codepoint` and style `s`.
 *
 * Clipped against the canvas. Cheap enough for full-widget backgrounds.
 */
void flv_canvas_fill(flv_canvas *c, flv_rect r,
					 unsigned cp, flv_style s)
{
	for (int y = r.y; y < r.y + r.h; y++)
		for (int x = r.x; x < r.x + r.w; x++)
			canvas_put(c, x, y, cp, s);
}

/*
 * flv_canvas_hline - Draw a horizontal run of `codepoint`.
 *
 * Clipped against the canvas. Convenience wrapper around canvas_put().
 */
void flv_canvas_hline(flv_canvas *c, int x, int y, int len,
					  unsigned cp, flv_style s)
{
	for (int i = 0; i < len; i++) canvas_put(c, x + i, y, cp, s);
}

/*
 * flv_canvas_vline - Draw a vertical run of `codepoint`.
 *
 * Clipped against the canvas. Convenience wrapper around canvas_put().
 */
void flv_canvas_vline(flv_canvas *c, int x, int y, int len,
					  unsigned cp, flv_style s)
{
	for (int i = 0; i < len; i++) canvas_put(c, x, y + i, cp, s);
}

/* ------------------------------------------------------------------ */
/*  Backend-specific helpers                                           */
/* ------------------------------------------------------------------ */

/*
 * flv_backend_canvas_from_window - Wrap an ncurses WINDOW as a canvas.
 *
 * The rect determines the clipping area in absolute screen coordinates.
 * The returned canvas is heap-allocated and must be released with
 * flv_backend_canvas_free().
 */
flv_canvas *flv_backend_canvas_from_window(WINDOW *win, flv_rect r)
{
	flv_canvas *c = malloc(sizeof(*c));
	if (!c) return NULL;
	c->win  = win;
	c->rect = r;
	return c;
}

/*
 * flv_canvas_set_rect - Temporarily change the canvas clip rect.
 *
 * Useful for clipping children to a scroll viewport or a layout slot.
 * The caller must save the previous rect with flv_canvas_rect() and
 * restore it with flv_canvas_set_rect() after drawing.
 */
void flv_canvas_set_rect(flv_canvas *c, flv_rect r)
{
	if (c) c->rect = r;
}

/*
 * flv_backend_canvas_free - Release a canvas created by the backend.
 * Does not touch the underlying WINDOW.
 */
void flv_backend_canvas_free(flv_canvas *c) { free(c); }

/*
 * flv_backend_enable_mouse - Turn on mouse click and motion events.
 *
 * Enables click events and motion events (needed for hover states).
 * Motion tracking requires the terminal to support xterm 1003 mode.
 */
void flv_backend_enable_mouse(void)
{
	mousemask(ALL_MOUSE_EVENTS | REPORT_MOUSE_POSITION, NULL);

	/*
	 * Ask the terminal to report all motion, not just clicks. This is
	 * needed for hover effects (e.g., highlighting a button before
	 * clicking it). The escape sequence is the standard xterm 1003
	 * mode. ncurses usually sends it, but some older builds do not.
	 */
	fputs("\033[?1003h", stdout);
	fflush(stdout);
}

/*
 * flv_backend_disable_mouse - Turn off all mouse reporting.
 *
 * Sends the corresponding escape sequences to the terminal so it
 * stops emitting mouse events. Call this before endwin() to prevent
 * stray escape codes from leaking into the shell prompt.
 */
void flv_backend_disable_mouse(void)
{
	/*
	 * Disable every mouse reporting mode we might have enabled.
	 * Sending all four "disable" sequences is idempotent and safe:
	 * unknown sequences are ignored by the terminal.
	 *
	 * Doing this before endwin() prevents stray escape sequences
	 * from leaking into the shell prompt after the program exits.
	 */
	fputs("\033[?1000l\033[?1002l\033[?1003l\033[?1006l", stdout);
	fflush(stdout);
	mousemask(0, NULL);
}
