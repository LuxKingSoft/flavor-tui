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
 *   - flv_border_none()     no border (widget draws its own background)
 *   - flv_border_single()   Unicode light box drawing:  ┌ ─ ┐
 *   - flv_border_heavy()    Unicode heavy box drawing:  ┏ ━ ┓
 *   - flv_border_double()   Unicode double box drawing: ╔ ═ ╗
 *   - flv_border_rounded()  Unicode arc corners:        ╭ ─ ╮
 *   - flv_border_ascii()    ASCII fallback:             + - |
 *   - flv_border_block()    Solid block edges:          █ ▄ █
 *
 * Font notes:
 *   Light box drawing characters (U+2500 series) are designed to
 *   connect across cells, but a few monospace fonts render them as
 *   short dashes with visible gaps. Heavy (U+2501) and double (U+2550)
 *   variants are thicker and tend to connect properly even in those
 *   fonts. Block elements (U+2584, U+2588) always connect because they
 *   fill the entire cell.
 *
 *   If a terminal shows a broken frame with flv_border_single(),
 *   try flv_border_heavy() or flv_border_block().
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
} flv_border_style;

flv_border_style flv_border_none(void);
flv_border_style flv_border_single(void);
flv_border_style flv_border_heavy(void);
flv_border_style flv_border_double(void);
flv_border_style flv_border_rounded(void);
flv_border_style flv_border_ascii(void);
flv_border_style flv_border_block(void);

#endif /* FLAVOR_BORDER_H */
