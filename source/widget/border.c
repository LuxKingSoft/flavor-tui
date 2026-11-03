#include "widget/border.h"

/*
 * border.c - Implementation of preset border styles.
 *
 * Every function returns a flv_border_style struct by value. The
 * struct contains the six codepoints required to draw a border (four
 * corners plus horizontal and vertical edges) and an `enabled` flag.
 * The library keeps no state for these; they are pure constructors.
 */

/*
 * flv_border_none - No border.
 *
 * All fields are zero, including `enabled`, so the widget will not
 * draw any border characters. The widget is still responsible for
 * drawing its own background.
 */
flv_border_style flv_border_none(void)
{
    flv_border_style b = { 0, 0, 0, 0, 0, 0, 0 };
    return b;
}

/*
 * flv_border_single - Unicode light box drawing.
 *
 * Characters:
 *   Top-left     U+250C ┌
 *   Top-right    U+2510 ┐
 *   Bottom-left  U+2514 └
 *   Bottom-right U+2518 ┘
 *   Horizontal   U+2500 ─
 *   Vertical     U+2502 │
 */
flv_border_style flv_border_single(void)
{
    flv_border_style b = {
        0x250C, 0x2510, 0x2514, 0x2518,
        0x2500, 0x2502, 1
    };
    return b;
}

/*
 * flv_border_heavy - Unicode heavy box drawing.
 *
 * Characters:
 *   Top-left     U+250F ┏
 *   Top-right    U+2513 ┓
 *   Bottom-left  U+2517 ┗
 *   Bottom-right U+251B ┛
 *   Horizontal   U+2501 ━
 *   Vertical     U+2503 ┃
 */
flv_border_style flv_border_heavy(void)
{
    flv_border_style b = {
        0x250F, 0x2513, 0x2517, 0x251B,
        0x2501, 0x2503, 1
    };
    return b;
}

/*
 * flv_border_double - Unicode double box drawing.
 *
 * Characters:
 *   Top-left     U+2554 ╔
 *   Top-right    U+2557 ╗
 *   Bottom-left  U+255A ╚
 *   Bottom-right U+255D ╝
 *   Horizontal   U+2550 ═
 *   Vertical     U+2551 ║
 */
flv_border_style flv_border_double(void)
{
    flv_border_style b = {
        0x2554, 0x2557, 0x255A, 0x255D,
        0x2550, 0x2551, 1
    };
    return b;
}

/*
 * flv_border_rounded - Unicode rounded corners.
 *
 * Characters:
 *   Top-left     U+256D ╭
 *   Top-right    U+256E ╮
 *   Bottom-left  U+2570 ╰
 *   Bottom-right U+256F ╯
 *   Horizontal   U+2500 ─
 *   Vertical     U+2502 │
 */
flv_border_style flv_border_rounded(void)
{
    flv_border_style b = {
        0x256D, 0x256E, 0x2570, 0x256F,
        0x2500, 0x2502, 1
    };
    return b;
}

/*
 * flv_border_ascii - ASCII fallback border.
 *
 * Uses only ASCII characters, so it works on any terminal regardless
 * of Unicode support. The visual result is simpler but universally
 * compatible.
 */
flv_border_style flv_border_ascii(void)
{
    /* Universal fallback for terminals without Unicode support. */
    flv_border_style b = { '+', '+', '+', '+', '-', '|', 1 };
    return b;
}

/*
 * flv_border_block - Solid block edges.
 *
 * Uses full block characters (U+2588) for corners and vertical sides,
 * and a lower half block (U+2584) for the top edge. This combination
 * creates a continuous frame even on fonts that render box-drawing
 * characters with padding.
 *
 * Why this specific combination:
 *   - Corners use full block (U+2588) to fill the cell completely.
 *   - The top edge uses a lower half block (U+2584) instead of a
 *     full block so it sits at the bottom half of the cell. This
 *     creates a smooth visual connection with the vertical sides
 *     below it (which start at row 1) without leaving a gap.
 *   - The sides use full block (U+2588) so they span the entire
 *     height of each cell, making the frame look continuous even
 *     on fonts that render box-drawing characters with padding.
 */
flv_border_style flv_border_block(void)
{
    flv_border_style b = {
        0x2588, 0x2588, 0x2588, 0x2588, /* █ █ █ █ */
        0x2584, 0x2588, 1               /* ▄ █     */
    };
    return b;
}
