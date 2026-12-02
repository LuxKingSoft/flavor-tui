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
 *   - Indices 0..7      : the eight standard ANSI colors.
 *   - Indices 8..15     : their bright variants (terminal-dependent).
 *   - Indices 16..255   : the 256-color palette (terminal-dependent).
 *   - Indices TrueColor : (terminal-dependent).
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

/*
 * flv_attr - Text attributes that can be combined with bitwise OR.
 *
 * Each value corresponds to a visual effect that the backend maps to
 * the underlying terminal capabilities. Not all terminals support all
 * attributes; unsupported ones are silently ignored.
 */
typedef enum {
	FLV_ATTR_NONE      = 0,
	FLV_ATTR_BOLD      = 1 << 0,   /* Bold or increased intensity        */
	FLV_ATTR_DIM       = 1 << 1,   /* Dim or decreased intensity         */
	FLV_ATTR_UNDERLINE = 1 << 2,   /* Underlined text                    */
	FLV_ATTR_REVERSE   = 1 << 3,   /* Swap fg and bg                     */
	FLV_ATTR_BLINK     = 1 << 4,   /* Blinking text                      */
	FLV_ATTR_ITALIC    = 1 << 5    /* Italic text (terminal-dependent)   */
} flv_attr;

/*
 * FLV_COLOR_DEFAULT - Sentinel value for the terminal's default color.
 *
 * Can be used for both foreground and background. The backend maps it
 * to the terminal's configured default color, allowing widgets to
 * blend with the user's theme.
 */
#define FLV_COLOR_DEFAULT (-1)

/*
 * FLV_COLOR_TRANSPARENT - Sentinel meaning "keep whatever color is
 * already in the cell".
 *
 * Only meaningful for the bg component of a style passed to
 * flv_canvas_put() / flv_canvas_fill() / flv_canvas_text().
 * It lets a widget draw characters without overwriting the
 * background that a parent container already painted, which is what
 * static-text widgets need to blend into their surroundings
 * (equivalent to an inline element in HTML whose background wraps
 * only the text, not the whole line).
 *
 * Resolved inside flv_canvas_put(); the renderer never sees it.
 * Ignored by flv_style_default() and by anything that does not go
 * through the canvas write path.
 */
#define FLV_COLOR_TRANSPARENT (-2)

/*
 * flv_style - Combination of foreground color, background color, and
 *             text attributes.
 *
 * Colors can be specified as:
 *   - FLV_COLOR_DEFAULT (-1) for the terminal's default color.
 *   - An index from 0 to 255 for the standard 256-color palette.
 *   - A 24-bit RGB hex value (e.g., 0xFF5500) if the terminal supports
 *     TrueColor (the backend will gracefully fall back to 256 colors
 *     if TrueColor is not available).
 */
typedef struct {
	int      fg;          /* palette index, RGB hex, or FLV_COLOR_DEFAULT */
	int      bg;          /* palette index, RGB hex, or FLV_COLOR_DEFAULT */
	unsigned attrs;       /* bitwise OR of flv_attr values                */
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

/*
 * flv_style_equal - True if two styles render identically.
 *
 * Compares fg, bg and attrs. Used to short-circuit work that
 * would produce no visible change (e.g. the flash-on-click path
 * in flv_widget_emit_click). Two styles with the same logical
 * colors but different encodings (e.g. FLV_COLOR_DEFAULT vs an
 * explicit palette index that happens to match the terminal
 * default) are still considered different: the caller has expressed
 * a distinct intent, and we treat it as such.
 */
static inline int flv_style_equal(flv_style a, flv_style b)
{
	return a.fg    == b.fg
		&& a.bg    == b.bg
		&& a.attrs == b.attrs;
}

#endif /* FLAVOR_ATTR_H */
