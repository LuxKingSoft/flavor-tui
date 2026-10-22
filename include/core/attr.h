#ifndef FLAVOR_ATTR_H
#define FLAVOR_ATTR_H

/*
 * core/attr.h - Portable text attributes and colors.
 *
 * The toolkit deliberately does not expose ncurses' A_* macros. Widget
 * code uses these enum values, and the backend maps them to whatever
 * the underlying terminal library provides. This keeps every widget
 * free of <ncurses.h> and allows a headless backend for tests.
 *
 * Colors:
 *   - Indices 0..7   : the eight standard ANSI colors.
 *   - Indices 8..15  : their bright variants (terminal-dependent).
 *   - Indices 16..255: the 256-color palette (terminal-dependent).
 *   - FLV_COLOR_DEFAULT (-1): terminal's default fg or bg.
 *
 *   The backend transparently falls back to fewer colors on terminals
 *   that do not support the full 256-color palette.
 *
 * Attributes:
 *   FLV_ATTR_REVERSE is the only one that can be implemented without
 *   extra color pairs: the backend simply swaps fg and bg for the
 *   cells it draws. This makes it cheap for hover states.
 */

typedef enum {
	FLV_ATTR_NONE      = 0,
	FLV_ATTR_BOLD      = 1 << 0,
	FLV_ATTR_DIM       = 1 << 1,
	FLV_ATTR_UNDERLINE = 1 << 2,
	FLV_ATTR_REVERSE   = 1 << 3,   /* swap fg and bg               */
	FLV_ATTR_BLINK     = 1 << 4,
	FLV_ATTR_ITALIC    = 1 << 5
} flv_attr;

#define FLV_COLOR_DEFAULT (-1)

/*
 * flv_style - Combination of foreground color, background color, and
 *             text attributes.
 *
 * Passed by value throughout the toolkit. The backend maintains an
 * internal cache of (fg, bg) pairs, so applying the same style to
 * many cells is nearly free after the first call.
 */
typedef struct {
	int      fg;          /* palette index, or FLV_COLOR_DEFAULT */
	int      bg;          /* palette index, or FLV_COLOR_DEFAULT */
	unsigned attrs;       /* bitwise OR of flv_attr values       */
} flv_style;

/*
 * flv_style_make - Construct a style from its three components.
 */
static inline flv_style flv_style_make(int fg, int bg, unsigned attrs)
{
	flv_style s;
	s.fg    = fg;
	s.bg    = bg;
	s.attrs = attrs;
	return s;
}

/*
 * flv_style_default - A style that inherits everything from the
 *                     terminal's defaults: default fg, default bg,
 *                     no attributes.
 *
 * Useful as a neutral starting point and as the "unset" sentinel for
 * widgets that inherit from their surroundings (e.g., a window's
 * title_style inherits from the title bar when left as default).
 */
static inline flv_style flv_style_default(void)
{
	return flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
						  FLV_ATTR_NONE);
}

#endif /* FLAVOR_ATTR_H */
