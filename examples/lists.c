/*
 * lists.c - Example: Two scrollable lists in a horizontal layout.
 *
 * This example demonstrates:
 *   - Using the tui_layout container (horizontal direction).
 *   - Managing focus between multiple widgets with Tab.
 *   - Handling selection events with tui_list.
 *   - Customizing the window title bar and border.
 *   - Updating the UI in response to user actions (without printf,
 *     which would break the ncurses display).
 */

#include "widget/window.h"
#include "widget/layout.h"
#include "widget/list.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/*
 * on_activate - Callback invoked when the user presses Enter or
 *               clicks on a list item.
 *
 * `l`   : The list that triggered the event.
 * `idx` : The index of the activated item (equivalent to l->selected).
 * `user`: The opaque pointer registered via tui_list_set_on_activate().
 *
 * In this example, we use `user` to pass the main window. This allows
 * us to update the window title to display the selected item, giving
 * the user visual feedback without breaking the ncurses screen buffer.
 */
static void on_activate(tui_list *l, int idx, void *user) {
	tui_window *win = (tui_window *)user;

	/* idx is the exact index of the activated item */
	if (idx >= 0 && idx < l->count) {
		const char *text = l->items[idx];

		/* Update the window title to show the selection */
		char title[128];
		snprintf(title, sizeof(title), "Selected: %s", text);

		/* Preserve the current border style, but change the title */
		tui_window_set_border(win, tui_border_block(),
							  tui_style_make(6, TUI_COLOR_DEFAULT, 0),
							  title);
	}
}

int main(void) {
	setlocale(LC_ALL, "");

	/* Initialize ncurses */
	initscr();
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);

	/* Initialize flavorcurses */
	tui_backend_init();
	tui_backend_enable_mouse();

	/* Canvas covering the entire screen */
	tui_canvas *canvas = tui_backend_canvas_from_window(
		stdscr, tui_rect_make(0, 0, COLS, LINES));

	/* Main window */
	tui_window *win = tui_window_new();
	win->base.rect = tui_rect_make(2, 1, COLS - 4, LINES - 2);

	tui_window_set_screen_rect(win, tui_rect_make(0, 0, COLS, LINES));
	tui_window_set_hide_top_line(win, 1);

	/* Window styling */
	tui_window_set_border(win, tui_border_block(),
						  tui_style_make(6, TUI_COLOR_DEFAULT, 0),
						  "Music Library");

	/* Title bar: blue background, bright-white text */
	tui_style bar = tui_style_make(15, 4, TUI_ATTR_NONE);
	tui_window_set_title_bar_style(win, bar);
	win->title_style = tui_style_make(TUI_COLOR_DEFAULT,
									  TUI_COLOR_DEFAULT,
								   TUI_ATTR_BOLD);

	/* Close button: red normal, bright red on hover */
	tui_style close_n = tui_style_make(15, 1, TUI_ATTR_BOLD);
	tui_style close_h = tui_style_make(15, 9, TUI_ATTR_BOLD);
	tui_window_set_button_style(win, TUI_WINDOW_BTN_CLOSE,
								close_n, close_h);

	/* Create a horizontal layout */
	tui_layout *layout = tui_layout_new(TUI_LAYOUT_HORIZONTAL);
	tui_layout_config(layout, 1, 1); /* margin=1, spacing=1 */

	/* Create two lists */
	tui_list *list1 = tui_list_new();
	tui_list *list2 = tui_list_new();

	for (int i = 0; i < 50; i++) {
		char buf[64];
		snprintf(buf, sizeof(buf), "List 1 - Item %d", i);
		tui_list_add(list1, buf);

		snprintf(buf, sizeof(buf), "List 2 - Item %d", i);
		tui_list_add(list2, buf);
	}

	/* Register the callback, passing `win` as context */
	tui_list_set_on_activate(list1, on_activate, win);
	tui_list_set_on_activate(list2, on_activate, win);

	/* Add lists to layout, and layout to window */
	tui_layout_add(layout, (tui_widget *)list1);
	tui_layout_add(layout, (tui_widget *)list2);
	tui_window_add_child(win, (tui_widget *)layout);

	/* Initial focus setup */
	win->focused_index = 0;
	layout->focused_index = 0;
	list1->base.focused = 1;
	list2->base.focused = 0;

	/* Main event loop */
	int running = 1;
	while (running) {
		erase();
		tui_widget_draw((tui_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 'q' || ch == 27) { running = 0; continue; }

		/* Mouse events */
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

		/* Keyboard events */
		if (!tui_widget_handle_key((tui_widget *)win, ch)) {
			/* Shortcuts for window controls */
			switch (ch) {
				case 'm':
					tui_window_activate_button(win, TUI_WINDOW_BTN_MAXIMIZE);
					break;
				case 'x':
					tui_window_activate_button(win, TUI_WINDOW_BTN_CLOSE);
					if (tui_window_is_closed(win)) running = 0;
					break;
			}
		}

		/* Keep the maximize target synced with the terminal size */
		tui_window_set_screen_rect(win, tui_rect_make(0, 0, COLS, LINES));
	}

	/* Cleanup */
	tui_backend_disable_mouse();
	tui_widget_destroy((tui_widget *)win); /* destroys children? No, win doesn't own them */

	/* In a real app, we should destroy the layout and lists separately if we
	 * don't have a tree destroy function. But since the process exits,
	 * the OS cleans up. For correctness: */
	tui_widget_destroy((tui_widget *)list1);
	tui_widget_destroy((tui_widget *)list2);
	/* Note: layout will be destroyed when we destroy the window? No,
	 * window just frees the array of pointers. We should destroy it. */
	tui_widget_destroy((tui_widget *)layout);

	tui_backend_canvas_free(canvas);
	endwin();

	return 0;
}
