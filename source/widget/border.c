#include "widget/border.h"

tui_border_style tui_border_none(void)
{
    tui_border_style b = { 0, 0, 0, 0, 0, 0, 0 };
    return b;
}

tui_border_style tui_border_single(void)
{
    /* U+250C ┌  U+2510 ┐  U+2514 └  U+2518 ┘  U+2500 ─  U+2502 │ */
    tui_border_style b = {
        0x250C, 0x2510, 0x2514, 0x2518,
        0x2500, 0x2502, 1
    };
    return b;
}

tui_border_style tui_border_heavy(void)
{
    /* U+250F ┏  U+2513 ┓  U+2517 ┗  U+251B ┛  U+2501 ━  U+2503 ┃ */
    tui_border_style b = {
        0x250F, 0x2513, 0x2517, 0x251B,
        0x2501, 0x2503, 1
    };
    return b;
}

tui_border_style tui_border_double(void)
{
    /* U+2554 ╔  U+2557 ╗  U+255A ╚  U+255D ╝  U+2550 ═  U+2551 ║ */
    tui_border_style b = {
        0x2554, 0x2557, 0x255A, 0x255D,
        0x2550, 0x2551, 1
    };
    return b;
}

tui_border_style tui_border_rounded(void)
{
    /* U+256D ╭  U+256E ╮  U+2570 ╰  U+256F ╯  U+2500 ─  U+2502 │ */
    tui_border_style b = {
        0x256D, 0x256E, 0x2570, 0x256F,
        0x2500, 0x2502, 1
    };
    return b;
}

tui_border_style tui_border_ascii(void)
{
    tui_border_style b = { '+', '+', '+', '+', '-', '|', 1 };
    return b;
}

tui_border_style tui_border_block(void)
{
    /*
     * Uses block elements to guarantee perfect alignment with the
     * title bar background.
     * Corners: Full block (█)
     * Top/Bottom: Lower/Upper half block (▄ / ▀)
     * Sides: Left/Right half block (▌ / ▐) or Full block (█)
     *
     * Since our border struct only has one `v` (vertical), we use
     * a Full Block (█) for the sides to ensure they touch the edges.
     */
    tui_border_style b = {
        0x2588, 0x2588, 0x2588, 0x2588, /* █ █ █ █ */
        0x2584, 0x2588, 1               /* ▄ █ */
    };
    return b;
}
