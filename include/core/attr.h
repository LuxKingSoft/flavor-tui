#ifndef TUI_ATTR_H
#define TUI_ATTR_H

/*
 * tui/attr.h - Portable text attributes.
 *
 * The toolkit does not expose ncurses' A_* macros directly. Callers
 * use these enum values, and the ncurses backend maps them to the
 * corresponding attributes. This keeps widget code free of <ncurses.h>
 * and makes it testable with a headless backend.
 *
 * Colors are indexed in the 256-color palette when available, and
 * fall back to the 8-color palette otherwise. The special value
 * TUI_COLOR_DEFAULT means "use the terminal's default fg/bg".
 */

typedef enum {
	TUI_ATTR_NONE      = 0,
	TUI_ATTR_BOLD      = 1 << 0,
	TUI_ATTR_DIM       = 1 << 1,
	TUI_ATTR_UNDERLINE = 1 << 2,
	TUI_ATTR_REVERSE   = 1 << 3,   /* swap fg/bg                    */
	TUI_ATTR_BLINK     = 1 << 4,
	TUI_ATTR_ITALIC    = 1 << 5
} tui_attr;

#define TUI_COLOR_DEFAULT (-1)

/*
 * tui_style - Combination of fg/bg colors and attributes.
 *
 * Passed by value. The backend caches pairs internally, so setting
 * the same (fg, bg) repeatedly is cheap.
 */
typedef struct {
	int      fg;          /* palette index, or TUI_COLOR_DEFAULT */
	int      bg;          /* palette index, or TUI_COLOR_DEFAULT */
	unsigned attrs;       /* bitwise OR of tui_attr values       */
} tui_style;

static inline tui_style tui_style_make(int fg, int bg, unsigned attrs)
{
	tui_style s;
	s.fg    = fg;
	s.bg    = bg;
	s.attrs = attrs;
	return s;
}

static inline tui_style tui_style_default(void)
{
	return tui_style_make(TUI_COLOR_DEFAULT, TUI_COLOR_DEFAULT, TUI_ATTR_NONE);
}

#endif /* TUI_ATTR_H */
