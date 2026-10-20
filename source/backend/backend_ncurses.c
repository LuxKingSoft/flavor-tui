#include "core/canvas.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/*  Color pair cache                                                   */
/* ------------------------------------------------------------------ */

/*
 * ncurses limits the number of color pairs to COLOR_PAIRS (typically
 * 256, but 64 on 8-color terminals). We allocate pairs lazily:
 *
 *   - Pair 0 is reserved by ncurses as the default pair and cannot
 *     be redefined. Our cache starts at pair 1.
 *   - The first time a (fg, bg) combination is requested, we call
 *     init_pair() and remember the result.
 *   - Subsequent requests for the same (fg, bg) return the cached
 *     pair without calling init_pair() again.
 *   - If we run out of pairs, we fall back to pair 0 (default), so
 *     the widget still draws (just without the requested colors).
 *
 * -1 (TUI_COLOR_DEFAULT) is mapped to ncurses' -1, which means
 * "terminal default color" -- but only after use_default_colors()
 * has been called. backend_init() takes care of that.
 */

#define PAIR_CACHE_MAX 256

struct pair_slot {
	int   fg;     /* mapped value: -1 = default, else palette idx */
	int   bg;
	short pair;   /* ncurses pair number, >= 1                  */
};

static struct pair_slot g_cache[PAIR_CACHE_MAX];
static int              g_cache_count = 0;   /* filled slots         */
static int              g_next_pair   = 1;   /* next pair to assign  */
static int              g_colors_ok  = 0;    /* has_colors() result  */

void tui_backend_init(void)
{
	if (g_colors_ok) return;              /* idempotent            */

		g_colors_ok = has_colors() ? 1 : 0;
	if (!g_colors_ok) return;

	start_color();
	use_default_colors();                 /* enables -1             */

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
 * pair_for - Return the ncurses pair number for (fg, bg).
 *
 * Returns 0 (default pair) if:
 *   - colors are not available,
 *   - the pair cache is full,
 *   - init_pair() fails.
 */
static short pair_for(int fg, int bg)
{
	if (!g_colors_ok) return 0;

	int nfg = (fg == TUI_COLOR_DEFAULT) ? -1 : fg;
	int nbg = (bg == TUI_COLOR_DEFAULT) ? -1 : bg;

	/* Cache hit. */
	for (int i = 0; i < g_cache_count; i++) {
		if (g_cache[i].fg == nfg && g_cache[i].bg == nbg)
			return g_cache[i].pair;
	}

	/* Out of room? */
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

/*
 * tui_backend_create_canvas - Helper to build a canvas from a WINDOW.
 *
 * Kept in the backend so callers do not need to know the internal
 * representation of tui_canvas.
 */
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

	/* Explicitly request all-motion reporting on xterm-compatible
	 * terminals. ncurses often handles this internally when
	 * REPORT_MOUSE_POSITION is set, but sending the escape sequence
	 * here is harmless and covers older curses builds. */
	fputs("\033[?1003h", stdout);
	fflush(stdout);
}

void tui_backend_disable_mouse(void)
{
	fputs("\033[?1000l\033[?1002l\033[?1003l\033[?1006l", stdout);
	fflush(stdout);
	mousemask(0, NULL);
}
