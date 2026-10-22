#include "widget/border.h"

/*
 * Preset border styles.
 *
 * All functions return a plain struct by value. The library keeps no
 * state for these; they are pure constructors.
 */

flv_border_style flv_border_none(void)
{
    /* All zeros: enabled = 0, so no characters are drawn. */
    flv_border_style b = { 0, 0, 0, 0, 0, 0, 0 };
    return b;
}

flv_border_style flv_border_single(void)
{
    /* U+250C ┌  U+2510 ┐  U+2514 └  U+2518 ┘  U+2500 ─  U+2502 │ */
    flv_border_style b = {
        0x250C, 0x2510, 0x2514, 0x2518,
        0x2500, 0x2502, 1
    };
    return b;
}

flv_border_style flv_border_heavy(void)
{
    /* U+250F ┏  U+2513 ┓  U+2517 ┗  U+251B ┛  U+2501 ━  U+2503 ┃ */
    flv_border_style b = {
        0x250F, 0x2513, 0x2517, 0x251B,
        0x2501, 0x2503, 1
    };
    return b;
}

flv_border_style flv_border_double(void)
{
    /* U+2554 ╔  U+2557 ╗  U+255A ╚  U+255D ╝  U+2550 ═  U+2551 ║ */
    flv_border_style b = {
        0x2554, 0x2557, 0x255A, 0x255D,
        0x2550, 0x2551, 1
    };
    return b;
}

flv_border_style flv_border_rounded(void)
{
    /* U+256D ╭  U+256E ╮  U+2570 ╰  U+256F ╯  U+2500 ─  U+2502 │ */
    flv_border_style b = {
        0x256D, 0x256E, 0x2570, 0x256F,
        0x2500, 0x2502, 1
    };
    return b;
}

flv_border_style flv_border_ascii(void)
{
    /* Universal fallback for terminals without Unicode support. */
    flv_border_style b = { '+', '+', '+', '+', '-', '|', 1 };
    return b;
}

flv_border_style flv_border_block(void)
{
    /*
     * Solid block edges.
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
    flv_border_style b = {
        0x2588, 0x2588, 0x2588, 0x2588, /* █ █ █ █ */
        0x2584, 0x2588, 1               /* ▄ █     */
    };
    return b;
}
