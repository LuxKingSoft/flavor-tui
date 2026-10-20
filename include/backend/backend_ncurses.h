#ifndef TUI_BACKEND_NCURSES_H
#define TUI_BACKEND_NCURSES_H

#include <ncurses.h>

#include "core/canvas.h"

/*
 * tui/backend_ncurses.h - ncurses backend for the canvas API.
 */

void tui_backend_init(void);
void tui_backend_shutdown(void);

/*
 * tui_backend_enable_mouse - Turn on mouse click and motion events.
 *
 * Must be called after initscr(). Enables:
 *   - click events (BUTTON1_PRESSED / BUTTON1_RELEASED / BUTTON1_CLICKED)
 *   - motion events (REPORT_MOUSE_POSITION), needed for hover
 *
 * Motion tracking is only supported by terminals that understand the
 * xterm 1003 mode (Konsole, xterm, GNOME Terminal, kitty, alacritty,
 * ...). On terminals that don't, clicks still work but hover is
 * inactive.
 */
void tui_backend_enable_mouse(void);
void tui_backend_disable_mouse(void);

tui_canvas *tui_backend_canvas_from_window(WINDOW *win, tui_rect r);
void        tui_backend_canvas_free(tui_canvas *c);

#endif
