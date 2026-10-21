#ifndef FLAVOR_BORDER_H
#define FLAVOR_BORDER_H

/*
 * widget/border.h - Border styles for framed widgets.
 *
 * A border is defined by six codepoints: four corners and two sides
 * (horizontal and vertical). The horizontal character is repeated
 * along the top and bottom edges; the vertical character is repeated
 * along the left and right edges.
 *
 * Preset styles:
 *   - tui_border_none()     no border (widget draws its own background)
 *   - tui_border_single()   Unicode light box drawing:  ┌ ─ ┐
 *   - tui_border_heavy()    Unicode heavy box drawing:  ┏ ━ ┓
 *   - tui_border_double()   Unicode double box drawing: ╔ ═ ╗
 *   - tui_border_rounded()  Unicode arc corners:        ╭ ─ ╮
 *   - tui_border_ascii()    ASCII fallback:             + - |
 *   - tui_border_block()    Solid block edges:          █ ▄ █
 *
 * Font notes:
 *   Light box drawing characters (U+2500 series) are designed to
 *   connect across cells, but a few monospace fonts render them as
 *   short dashes with visible gaps. Heavy (U+2501) and double (U+2550)
 *   variants are thicker and tend to connect properly even in those
 *   fonts. Block elements (U+2584, U+2588) always connect because they
 *   fill the entire cell.
 *
 *   If a terminal shows a broken frame with tui_border_single(),
 *   try tui_border_heavy() or tui_border_block().
 *
 * Extensibility:
 *   The struct is plain data, so callers can define their own style
 *   by filling the fields directly. This is the intended way to add
 *   new looks without touching the library.
 */

typedef struct {
	unsigned tl, tr, bl, br;   /* corners                       */
	unsigned h,  v;            /* horizontal and vertical sides  */
	int      enabled;          /* 0 = no border at all          */
} tui_border_style;

tui_border_style tui_border_none(void);
tui_border_style tui_border_single(void);
tui_border_style tui_border_heavy(void);
tui_border_style tui_border_double(void);
tui_border_style tui_border_rounded(void);
tui_border_style tui_border_ascii(void);
tui_border_style tui_border_block(void);

#endif /* FLAVOR_BORDER_H */
