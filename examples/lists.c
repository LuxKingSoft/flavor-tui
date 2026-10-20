#include "widget/window.h"
#include "widget/layout.h"
#include "widget/list.h"
#include "backend/backend_ncurses.h"
#include <ncurses.h>
#include <locale.h>
#include <stdlib.h>


static void on_activate(tui_list *l, int idx, void *user)
{
	// PARA QUE SIRVE EL USER e idx?'''''???????'
	// Imprimir abajo o actualizar el título de la ventana
	const char *text = tui_list_get_selected_text(l);
	// Ejemplo: podrías mostrar text en un footer o en el título.
	printf("Seleccionaste: %s\n", text);
	(void)user;
}

int main(void)
{
	setlocale(LC_ALL, "");

	initscr();
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);

	tui_backend_init();
	tui_backend_enable_mouse();

	tui_canvas *canvas = tui_backend_canvas_from_window(
		stdscr, tui_rect_make(0, 0, COLS, LINES));

	tui_window *win = tui_window_new();
	win->base.rect = tui_rect_make(2, 1, COLS - 4, LINES - 2);

	tui_window_set_screen_rect(win, tui_rect_make(0, 0, COLS, LINES));
	tui_window_set_hide_top_line(win, 1);

	/* Border: cyan heavy. */
	tui_window_set_border(win, tui_border_block(),
						  tui_style_make(6, TUI_COLOR_DEFAULT, 0),
						  "Music Library");

	/* Title bar: blue background, bright-white text. */
	tui_style bar = tui_style_make(15, 4, TUI_ATTR_NONE);
	tui_window_set_title_bar_style(win, bar);

	/* Title: inherits bg from bar, keeps its own BOLD. */
	win->title_style = tui_style_make(TUI_COLOR_DEFAULT,
									  TUI_COLOR_DEFAULT,
									  TUI_ATTR_BOLD);

	/* Close button: red normal, bright red on hover. */
	tui_style close_n = tui_style_make(15, 1, TUI_ATTR_BOLD);
	tui_style close_h = tui_style_make(15, 9, TUI_ATTR_BOLD);
	tui_window_set_button_style(win, TUI_WINDOW_BTN_CLOSE,
								close_n, close_h);

	/* Maximize button keeps the defaults (white on blue, reverse
	 * on hover), which already look good on the blue bar. */

	// 1. Creamos un layout vertical
	tui_layout *layout = tui_layout_new(TUI_LAYOUT_HORIZONTAL);
	tui_layout_config(layout, 1, 1); // 1 de margen exterior, 1 de separación

	// 2. Creamos dos listas
	tui_list *list1 = tui_list_new();
	tui_list *list2 = tui_list_new();

	for (int i = 0; i < 50; i++) {
		tui_list_add(list1, "Lista 1 - Item");
		tui_list_add(list2, "Lista 2 - Item");
	}

    // 3. Las añadimos al layout
    tui_layout_add(layout, (tui_widget*)list1);
    tui_layout_add(layout, (tui_widget*)list2);

	// 4. Añadimos el layout a la ventana
	tui_window_add_child(win, (tui_widget*)layout);

	/*tui_list *list = tui_list_new();
	list->base.rect = tui_window_content_rect(win);
	list->selected_style = tui_style_make(0, 7, TUI_ATTR_BOLD);
	tui_list_set_on_activate(list, on_activate, NULL);
	for (int i = 1; i <= 200; i++) {
		char buf[64];
		snprintf(buf, sizeof(buf), "Track %03d - Artist %d", i, i % 7);
		tui_list_add(list, buf);
	}*/

	win->focused_index = 0;       // La ventana enfoca a su único hijo (el layout)
	layout->focused_index = 0;    // El layout enfoca a su primer hijo (list1)
	list1->base.focused = 1;      // Le damos el foco visual a list1
	list2->base.focused = 0;

	int running = 1;
	while (running) {
		erase();
		tui_widget_draw((tui_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 'q' || ch == 27) { running = 0; continue; }

		if (ch == KEY_MOUSE) {
			MEVENT ev;
			if (getmouse(&ev) == OK) {
				if (ev.bstate & (BUTTON1_CLICKED | BUTTON1_RELEASED | BUTTON1_PRESSED)) {
					tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_CLICK, ev.x, ev.y);
				} else if (ev.bstate & REPORT_MOUSE_POSITION) {
					tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_MOVE, ev.x, ev.y);
				}
			}
			continue;
		}

		if (!tui_widget_handle_key((tui_widget *)win, ch)) {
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

		tui_window_set_screen_rect(win, tui_rect_make(0, 0, COLS, LINES));
	}

	tui_backend_disable_mouse();
	tui_widget_destroy((tui_widget *) list1);
	tui_widget_destroy((tui_widget *) list2);

	tui_widget_destroy((tui_widget *)win);
	tui_backend_canvas_free(canvas);
	endwin();
	return 0;
}
