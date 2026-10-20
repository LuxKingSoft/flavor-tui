#ifndef TUI_BORDER_H
#define TUI_BORDER_H

/*
 * tui/border.h - Border styles for framed widgets.
 *
 * A border style is defined by eight codepoints: four corners and
 * four sides. Horizontal and vertical sides are single codepoints
 * repeated along the edge.
 *
 * Presets provided:
 *   - tui_border_none()      no border (widget draws its own background)
 *   - tui_border_single()    Unicode light box drawing: ┌ ─ ┐
 *   - tui_border_heavy()     Unicode heavy box drawing: ┏ ━ ┓
 *   - tui_border_double()    Unicode double box drawing: ╔ ═ ╗
 *   - tui_border_rounded()   Unicode light box drawing with arc
 *                            corners: ╭ ─ ╮
 *   - tui_border_ascii()     ASCII fallback: + - |
 *
 * Font notes:
 *   Light box drawing characters (U+2500 series) are designed to
 *   connect across cells, but a handful of monospace fonts render
 *   them as short dashes with visible gaps. Heavy (U+2501 series)
 *   and double (U+2550 series) variants are thicker and more
 *   resilient: they tend to connect properly even in fonts where
 *   the light variants do not. If a terminal shows a broken frame
 *   with tui_border_single(), try tui_border_heavy() or
 *   tui_border_double().
 *
 * The struct is plain data so users can define their own style,
 * e.g. with block elements (▀ ▄ █) for a very solid frame, or with
 * ASCII for terminals without Unicode support.
 */

typedef struct {
	unsigned tl, tr, bl, br;   /* corners          */
	unsigned h,  v;            /* horizontal/vertical sides */
	int      enabled;          /* 0 = no border at all */
} tui_border_style;

tui_border_style tui_border_none(void);
tui_border_style tui_border_single(void);
tui_border_style tui_border_heavy(void);
tui_border_style tui_border_double(void);
tui_border_style tui_border_rounded(void);
tui_border_style tui_border_ascii(void);
tui_border_style tui_border_block(void);

#endif /* TUI_BORDER_H */
