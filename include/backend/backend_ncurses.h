#ifndef FLAVOR_BACKEND_NCURSES_H
#define FLAVOR_BACKEND_NCURSES_H

#include <ncurses.h>

#include "core/canvas.h"

/*
 * backend/backend_ncurses.h - ncurses implementation of the canvas.
 *
 * This is the only header in the toolkit that includes <ncurses.h>.
 * The reason is that the backend API is inherently tied to ncurses:
 * it hands out WINDOW* handles and wires mouse events through
 * mousemask()/getmouse(). Widgets and the canvas abstraction stay
 * free of ncurses; only the application's main loop needs to know
 * about it.
 *
 * Lifecycle:
 *   initscr();
 *   tui_backend_init();
 *   tui_backend_enable_mouse();      // optional
 *   ... build widgets, run main loop ...
 *   tui_backend_disable_mouse();
 *   endwin();
 */

/*
 * tui_backend_init - Initialize colors and the internal pair cache.
 *
 * Must be called once after initscr() and before any widget draws.
 * Idempotent: subsequent calls are no-ops.
 *
 * Uses start_color() and use_default_colors() so that
 * TUI_COLOR_DEFAULT (-1) maps to the terminal's default fg/bg.
 */
void tui_backend_init(void);

/*
 * tui_backend_shutdown - Release backend state.
 *
 * Currently resets the color cache. Does not touch ncurses itself;
 * the caller is still responsible for endwin().
 */
void tui_backend_shutdown(void);

/*
 * tui_backend_enable_mouse - Turn on mouse click and motion events.
 *
 * Must be called after initscr().
 *
 * Enables:
 *   - click events (BUTTON1_PRESSED / RELEASED / CLICKED)
 *   - motion events (REPORT_MOUSE_POSITION), needed for hover states
 *
 * Motion tracking is only supported by terminals that understand the
 * xterm 1003 mode (Konsole, xterm, GNOME Terminal, kitty, alacritty,
 * ...). On terminals that don't, clicks still work but hover is
 * inactive.
 */
void tui_backend_enable_mouse(void);

/*
 * tui_backend_disable_mouse - Turn off all mouse reporting.
 *
 * Sends the corresponding escape sequences to the terminal so it
 * stops emitting mouse events. Call this before endwin() to prevent
 * stray escape codes from leaking into the shell prompt.
 */
void tui_backend_disable_mouse(void);

/*
 * tui_backend_canvas_from_window - Wrap an ncurses WINDOW as a canvas.
 *
 * The rect determines the clipping area in absolute screen coordinates.
 * Most callers wrap stdscr with a rect covering the entire screen:
 *
 *   tui_canvas *c = tui_backend_canvas_from_window(
 *       stdscr, tui_rect_make(0, 0, COLS, LINES));
 *
 * The returned canvas is heap-allocated and must be released with
 * tui_backend_canvas_free().
 */
tui_canvas *tui_backend_canvas_from_window(WINDOW *win, tui_rect r);

/*
 * tui_backend_canvas_free - Release a canvas created by the backend.
 * Does not touch the underlying WINDOW.
 */
void tui_backend_canvas_free(tui_canvas *c);

#endif /* FLAVOR_BACKEND_NCURSES_H */
