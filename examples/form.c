/*
 * form.c - Example: Data entry form with input and button.
 *
 * This example demonstrates:
 *   - Creating a window with a classic border.
 *   - Using the tui_form container to stack widgets vertically.
 *   - Capturing keyboard input in a tui_inputarea.
 *   - Triggering a callback via a tui_button (keyboard or mouse).
 *   - Clearing the input field after submission.
 */

#include "widget/border.h"
#include "widget/window.h"
#include "widget/form.h"
#include "widget/inputarea.h"
#include "widget/button.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <locale.h>
#include <stdio.h>

/*
 * on_submit - Callback invoked when the "Buscar" button is clicked
 *             or activated via Enter/Space.
 *
 * `user` is the pointer passed to tui_button_new(). In this case,
 * it points to the tui_inputarea so we can clear it after reading.
 */
static void on_submit(void *user) {
	tui_inputarea *ia = (tui_inputarea *)user;

	/* In a real app, you would read the text here with
	 * tui_inputarea_get_text(ia) and perform a search. */

	/* Clear the input field for the next query. */
	tui_inputarea_set_text(ia, "");
}

int main(void) {
	setlocale(LC_ALL, "");

	/* Initialize ncurses */
	initscr();
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);

	/* Initialize the flavorcurses backend and mouse support */
	tui_backend_init();
	tui_backend_enable_mouse();

	/* Create the main canvas covering the whole screen */
	tui_canvas *canvas = tui_backend_canvas_from_window(
		stdscr, tui_rect_make(0, 0, COLS, LINES));

	/* Create the main window */
	tui_window *win = tui_window_new();
	win->base.rect = tui_rect_make(2, 2, COLS - 4, 15);
	tui_window_set_border(win, tui_border_double(),
						  tui_style_default(), "Music Search");

	/* Create a form container */
	tui_form *form = tui_form_new();
	tui_form_config(form, 1, 1); /* margin=1, spacing=1 */

	/* Create the input area */
	tui_inputarea *search_ia = tui_inputarea_new(30);
	tui_inputarea_set_text(search_ia, "Type here...");

	/* Create the submit button */
	tui_button *search_btn = tui_button_new("Search", on_submit, search_ia);
	tui_button_set_size(search_btn, 15, 3);
	tui_button_set_border(search_btn, tui_border_rounded(),
						  tui_style_default());

	/* Customize button styles */
	tui_style btn_hover = tui_style_make(TUI_COLOR_DEFAULT, 4, TUI_ATTR_BOLD);   /* Blue on hover */
	tui_style btn_pressed = tui_style_make(0, 7, TUI_ATTR_BOLD);                 /* White on press */
	tui_button_set_styles(search_btn, tui_style_default(),
						  btn_hover, btn_pressed);

	/* Assemble the UI tree */
	tui_form_add(form, (tui_widget *)search_ia);
	tui_form_add(form, (tui_widget *)search_btn);
	tui_window_add_child(win, (tui_widget *)form);

	/* The window has only one child (the form), so give it focus. */
	win->focused_index = 0;

	/* Main event loop */
	int running = 1;
	while (running) {
		erase();
		tui_widget_draw((tui_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 27) { running = 0; continue; } /* ESC to quit */

			/* Mouse event routing */
			if (ch == KEY_MOUSE) {
				MEVENT ev;
				if (getmouse(&ev) == OK) {
					if (ev.bstate & BUTTON1_PRESSED) {
						tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_PRESS, ev.x, ev.y);
					} else if (ev.bstate & BUTTON1_RELEASED) {
						tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_RELEASE, ev.x, ev.y);
					} else if (ev.bstate & BUTTON1_CLICKED) {
						tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_CLICK, ev.x, ev.y);
					} else if (ev.bstate & REPORT_MOUSE_POSITION) {
						tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_MOVE, ev.x, ev.y);
					}
				}
				continue;
			}

			/* Keyboard event routing */
			tui_widget_handle_key((tui_widget *)win, ch);
	}

	/* Cleanup */
	tui_backend_disable_mouse();
	tui_widget_destroy((tui_widget *)win);
	tui_backend_canvas_free(canvas);
	endwin();

	return 0;
}
