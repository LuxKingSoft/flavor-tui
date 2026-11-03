/*
 * lists.c - Example: Two scrollable lists in a horizontal layout.
 *
 * This example demonstrates:
 *   - Using the flv_layout container (horizontal direction).
 *   - Managing focus between multiple widgets with Tab.
 *   - Handling selection events with flv_list.
 *   - Customizing the window title bar and border.
 *   - Updating the UI in response to user actions (without printf,
 *     which would break the ncurses display).
 *   - Native focus events: on_focus_in / on_focus_out update the
 *     window title as focus moves between lists.
 *   - Disabled state: F2 toggles List 2. Its items are drawn with
 *     FLV_ATTR_DIM while disabled, and it no longer reacts to input.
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
 * `user`: The opaque pointer registered via flv_list_set_on_activate().
 *
 * In this example, we use `user` to pass the main window. This allows
 * us to update the window title to display the selected item, giving
 * the user visual feedback without breaking the ncurses screen buffer.
 */
static void on_activate(flv_list *l, int idx, void *user)
{
	flv_window *win = (flv_window *)user;

	/* idx is the exact index of the activated item */
	if (idx >= 0 && idx < l->count)
	{
		const char *text = l->items[idx];

		/* Update the window title to show the selection */
		char title[128];
		snprintf(title, sizeof(title), "Selected: %s", text);

		/* Preserve the current border style, but change the title */
		flv_window_set_border(win, flv_border_block(),
							  flv_style_make(6, FLV_COLOR_DEFAULT, 0),
							  title);
	}
}

/* Focus context for each list. */
typedef struct
{
	flv_window *win;
	const char *name;
} list_focus_ctx;

static void list_on_focus_in(flv_widget *self, void *user)
{
	(void)self;
	list_focus_ctx *ctx = (list_focus_ctx *)user;
	char title[128];

	snprintf(title, sizeof(title), "Focus: %s", ctx->name);
	flv_window_set_border(ctx->win, flv_border_block(),
						  flv_style_make(6, FLV_COLOR_DEFAULT, 0),
						  title);
}

static void list_on_focus_out(flv_widget *self, void *user)
{
	(void)self;
	list_focus_ctx *ctx = (list_focus_ctx *)user;

	flv_window_set_border(ctx->win, flv_border_block(),
						  flv_style_make(6, FLV_COLOR_DEFAULT, 0),
						  "Focus: (none)");
}

int main(void)
{
	setlocale(LC_ALL, "");

	/* Initialize ncurses */
	initscr();
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);

	/* Initialize flavorcurses */
	flv_backend_init();
	flv_backend_enable_mouse();

	/* Canvas covering the entire screen */
	flv_canvas *canvas = flv_backend_canvas_from_window(
		stdscr, flv_rect_make(0, 0, COLS, LINES));

	/* Main window */
	flv_window *win = flv_window_new();
	win->base.rect = flv_rect_make(2, 1, COLS - 4, LINES - 2);

	flv_window_set_screen_rect(win, flv_rect_make(0, 0, COLS, LINES));
	flv_window_set_hide_top_line(win, 1);

	/* Window styling */
	flv_window_set_border(win, flv_border_block(),
						  flv_style_make(6, FLV_COLOR_DEFAULT, 0),
						  "Music Library (F2 toggles List 2)");

	/* Title bar: blue background, bright-white text */
	flv_style bar = flv_style_make(15, 4, FLV_ATTR_NONE);
	flv_window_set_title_bar_style(win, bar);
	win->title_style = flv_style_make(FLV_COLOR_DEFAULT,
									  FLV_COLOR_DEFAULT,
									  FLV_ATTR_BOLD);

	/* Close button: red normal, bright red on hover */
	flv_style close_n = flv_style_make(15, 1, FLV_ATTR_BOLD);
	flv_style close_h = flv_style_make(15, 9, FLV_ATTR_BOLD);
	flv_window_set_button_style(win, FLV_WINDOW_BTN_CLOSE,
								close_n, close_h);

	/* Create a horizontal layout */
	flv_layout *layout = flv_layout_new(FLV_LAYOUT_HORIZONTAL);
	/*
	 * child_margin=1: each list is 1 cell from the layout border and
	 * with 2 cells between the two lists (1 from each margin). spacing=0
	 * because the margin itself already provides the separation, and thus the layout
	 * matches the 1/2/1 pattern seen in the forms example.
	 */
	flv_layout_config(layout, 1, 0);

	/* Create two lists */
	flv_list *list1 = flv_list_new();
	flv_list *list2 = flv_list_new();

	for (int i = 0; i < 50; i++)
	{
		char buf[64];
		snprintf(buf, sizeof(buf), "List 1 - Item %d", i);
		flv_list_add(list1, buf);

		snprintf(buf, sizeof(buf), "List 2 - Item %d", i);
		flv_list_add(list2, buf);
	}

	/* Register the activation callback, passing `win` as context */
	flv_list_set_on_activate(list1, on_activate, win);
	flv_list_set_on_activate(list2, on_activate, win);

	/* Focus contexts must outlive the callbacks. */
	list_focus_ctx ctx1 = { win, "List 1" };
	list_focus_ctx ctx2 = { win, "List 2" };

	list1->base.on_focus_in = list_on_focus_in;
	list1->base.on_focus_in_user = &ctx1;
	list1->base.on_focus_out = list_on_focus_out;
	list1->base.on_focus_out_user = &ctx1;

	list2->base.on_focus_in = list_on_focus_in;
	list2->base.on_focus_in_user = &ctx2;
	list2->base.on_focus_out = list_on_focus_out;
	list2->base.on_focus_out_user = &ctx2;

	/* Add lists to layout, and layout to window */
	flv_layout_add(layout, (flv_widget *)list1);
	flv_layout_add(layout, (flv_widget *)list2);
	flv_window_add_child(win, (flv_widget *)layout);

	/* Initial focus setup */
	win->focused_index = 0;
	layout->focused_index = 0;
	flv_widget_set_focused((flv_widget *)list1, 1);
	flv_widget_set_focused((flv_widget *)list2, 0);

	int list2_disabled = 0;
	int running = 1;
	while (running)
	{
		erase();
		flv_widget_draw((flv_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 'q' || ch == 27)
		{
			running = 0;
			continue;
		}

		/* F2 toggles List 2's disabled state. */
		if (ch == KEY_F(2))
		{
			list2_disabled = !list2_disabled;
			flv_widget_set_enabled((flv_widget *)list2,
								   list2_disabled ? 0 : 1);

			char title[128];
			snprintf(title, sizeof(title), "List 2 %s (F2)",
					 list2_disabled ? "disabled" : "enabled");
			flv_window_set_border(win, flv_border_block(),
								  flv_style_make(6, FLV_COLOR_DEFAULT, 0),
								  title);
			continue;
		}

		/* Mouse events */
		if (ch == KEY_MOUSE)
		{
			MEVENT ev;
			if (getmouse(&ev) == OK)
			{
				/*
				 * Use separate if statements instead of else-if.
				 * ncurses may report RELEASED and CLICKED in the same
				 * MEVENT. Using else-if would drop the CLICK event,
				 * and the button's click callback would never fire.
				 */
				if (ev.bstate & BUTTON1_PRESSED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_PRESS, ev.x, ev.y);
				if (ev.bstate & BUTTON1_RELEASED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_RELEASE, ev.x, ev.y);
				if (ev.bstate & BUTTON1_CLICKED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_CLICK, ev.x, ev.y);
				if (ev.bstate & REPORT_MOUSE_POSITION)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_MOVE, ev.x, ev.y);
			}
			continue;
		}

		/* Keyboard events */
		if (!flv_widget_handle_key((flv_widget *)win, ch))
		{
			/* Shortcuts for window controls */
			switch (ch)
			{
				case 'm':
					flv_window_activate_button(win, FLV_WINDOW_BTN_MAXIMIZE);
					break;
				case 'x':
					flv_window_activate_button(win, FLV_WINDOW_BTN_CLOSE);
					if (flv_window_is_closed(win)) running = 0;
					break;
			}
		}

		/* Keep the maximize target synced with the terminal size */
		flv_window_set_screen_rect(win, flv_rect_make(0, 0, COLS, LINES));
	}

	/* Cleanup */
	flv_backend_disable_mouse();

	/*
	 * The window does not own its children, so we must destroy them
	 * explicitly. In a real app, you would typically destroy the
	 * container first, then the leaves.
	 */
	flv_widget_destroy((flv_widget *)win);
	flv_widget_destroy((flv_widget *)list1);
	flv_widget_destroy((flv_widget *)list2);
	flv_widget_destroy((flv_widget *)layout);

	flv_backend_canvas_free(canvas);
	endwin();

	return 0;
}
