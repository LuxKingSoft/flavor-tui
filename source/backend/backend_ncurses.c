#include "core/canvas.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/*  Color pair cache                                                   */
/* ------------------------------------------------------------------ */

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

struct pair_slot {
	int   fg;     /* -1 = default, else palette index */
	int   bg;
	short pair;   /* ncurses pair number, >= 1        */
};

static struct pair_slot g_cache[PAIR_CACHE_MAX];
static int              g_cache_count = 0;
static int              g_next_pair   = 1;
static int              g_colors_ok   = 0;

void tui_backend_init(void)
{
	if (g_colors_ok) return;              /* idempotent */

		g_colors_ok = has_colors() ? 1 : 0;
	if (!g_colors_ok) return;

	start_color();
	use_default_colors();                 /* allows -1 as "default" */

	g_cache_count = 0;
	g_next_pair   = 1;
}

void tui_backend_shutdown(void)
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
 */
static short pair_for(int fg, int bg)
{
	if (!g_colors_ok) return 0;

	int nfg = (fg == TUI_COLOR_DEFAULT) ? -1 : fg;
	int nbg = (bg == TUI_COLOR_DEFAULT) ? -1 : bg;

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

struct tui_canvas {
	WINDOW  *win;
	tui_rect rect;
};

/* ------------------------------------------------------------------ */
/*  Low-level drawing                                                  */
/* ------------------------------------------------------------------ */

/*
 * canvas_put - Draw a single codepoint.
 *
 * Clipping logic:
 *   We check tui_rect_contains() before drawing. This is what makes
 *   the widget system safe: a widget can accidentally try to draw
 *   outside its rect and nothing bad happens.
 *
 * Why waddnwstr instead of waddch:
 *   waddch() only handles 8-bit characters. waddnwstr() handles wide
 *   characters (Unicode), which is mandatory for box-drawing and
 *   Nerd Font icons.
 */
static void canvas_put(tui_canvas *c, int x, int y,
					   unsigned cp, tui_style s)
{
	if (!tui_rect_contains(c->rect, x, y)) return;

	int attr = COLOR_PAIR(pair_for(s.fg, s.bg));
	if (s.attrs & TUI_ATTR_BOLD)      attr |= A_BOLD;
	if (s.attrs & TUI_ATTR_DIM)       attr |= A_DIM;
	if (s.attrs & TUI_ATTR_UNDERLINE) attr |= A_UNDERLINE;
	if (s.attrs & TUI_ATTR_REVERSE)   attr |= A_REVERSE;

	wchar_t wc = (wchar_t)cp;
	wattron(c->win, attr);
	mvwaddnwstr(c->win, y, x, &wc, 1);
	wattroff(c->win, attr);
}

/* ------------------------------------------------------------------ */
/*  Public canvas API                                                  */
/* ------------------------------------------------------------------ */

tui_rect tui_canvas_rect(const tui_canvas *c) { return c->rect; }

flavor_error tui_canvas_put(tui_canvas *c, int x, int y,
							unsigned cp, tui_style s)
{
	if (!c || cp == 0) return FLV_INVALID_ARG;
	canvas_put(c, x, y, cp, s);
	return FLV_OK;
}

/*
 * tui_canvas_text - Draw a UTF-8 string.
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
 */
int tui_canvas_text(tui_canvas *c, int x, int y,
					const char *utf8, tui_style s)
{
	int col = 0;
	const char *p = utf8;
	while (*p) {
		const unsigned char *u = (const unsigned char *)p;
		unsigned cp; int extra;
		if      ((*u & 0x80) == 0x00) { cp = *u;        extra = 0; }
		else if ((*u & 0xE0) == 0xC0) { cp = *u & 0x1F; extra = 1; }
		else if ((*u & 0xF0) == 0xE0) { cp = *u & 0x0F; extra = 2; }
		else if ((*u & 0xF8) == 0xF0) { cp = *u & 0x07; extra = 3; }
		else                          { p++; continue; }
		u++;
		for (int i = 0; i < extra; i++) {
			cp = (cp << 6) | (*u & 0x3F);
			u++;
		}
		p = (const char *)u;

		if (x + col >= c->rect.x + c->rect.w) break;
		canvas_put(c, x + col, y, cp, s);
		col++;
	}
	return col;
}

void tui_canvas_fill(tui_canvas *c, tui_rect r,
					 unsigned cp, tui_style s)
{
	for (int y = r.y; y < r.y + r.h; y++)
		for (int x = r.x; x < r.x + r.w; x++)
			canvas_put(c, x, y, cp, s);
}

void tui_canvas_hline(tui_canvas *c, int x, int y, int len,
					  unsigned cp, tui_style s)
{
	for (int i = 0; i < len; i++) canvas_put(c, x + i, y, cp, s);
}

void tui_canvas_vline(tui_canvas *c, int x, int y, int len,
					  unsigned cp, tui_style s)
{
	for (int i = 0; i < len; i++) canvas_put(c, x, y + i, cp, s);
}

/* ------------------------------------------------------------------ */
/*  Backend-specific helpers                                           */
/* ------------------------------------------------------------------ */

tui_canvas *tui_backend_canvas_from_window(WINDOW *win, tui_rect r)
{
	tui_canvas *c = malloc(sizeof(*c));
	if (!c) return NULL;
	c->win  = win;
	c->rect = r;
	return c;
}

void tui_backend_canvas_free(tui_canvas *c) { free(c); }

void tui_backend_enable_mouse(void)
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

void tui_backend_disable_mouse(void)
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
