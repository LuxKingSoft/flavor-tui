#include "widget/border.h"
#include "widget/window.h"
#include "widget/form.h"
#include "widget/inputarea.h"
#include "widget/button.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <locale.h>
#include <stdio.h>

static void on_submit(void *user) {
	tui_inputarea *ia = (tui_inputarea *)user;
	/* Aquí podrías hacer algo con el texto, como buscar una canción */
	tui_inputarea_set_text(ia, ""); /* Limpiar */
}

int main(void) {
	setlocale(LC_ALL, "");
	initscr(); cbreak(); noecho(); keypad(stdscr, TRUE); curs_set(0);

	tui_backend_init();
	tui_backend_enable_mouse();

	tui_canvas *canvas = tui_backend_canvas_from_window(stdscr, tui_rect_make(0, 0, COLS, LINES));

	tui_window *win = tui_window_new();
	win->base.rect = tui_rect_make(2, 2, COLS - 4, 15);
	tui_window_set_border(win, tui_border_double(), tui_style_default(), "Buscador de Música");

	/* 1. Crear el formulario */
	tui_form *form = tui_form_new();
	tui_form_config(form, 1, 1);

	/* 2. Crear los Input y Button */
	tui_inputarea *search_ia = tui_inputarea_new(30);
	tui_inputarea_set_text(search_ia, "Escribe aquí...");

	tui_button *search_btn = tui_button_new("Buscar", on_submit, search_ia);
	tui_button_set_size(search_btn, 15, 3);
	tui_button_set_border(search_btn, tui_border_rounded(), tui_style_default());

	tui_style btn_hover = tui_style_make(TUI_COLOR_DEFAULT, 4, TUI_ATTR_BOLD); /* Azul al pasar el ratón */
	tui_style btn_pressed = tui_style_make(0, 7, TUI_ATTR_BOLD); /* Blanco al presionar */
	tui_button_set_styles(search_btn, tui_style_default(), btn_hover, btn_pressed);

	/* 3. Añadir al formulario y el formulario a la ventana */
	tui_form_add(form, (tui_widget *)search_ia);
	tui_form_add(form, (tui_widget *)search_btn);

	tui_window_add_child(win, (tui_widget *)form);

	win->focused_index = 0;

	/* Bucle principal */
	int running = 1;
	while (running) {
		erase();
		tui_widget_draw((tui_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 27) { running = 0; continue; }

		if (ch == KEY_MOUSE) {
			MEVENT ev;
			if (getmouse(&ev) == OK) {
				if (ev.bstate & BUTTON1_PRESSED)
					tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_PRESS, ev.x, ev.y);
				else if (ev.bstate & BUTTON1_RELEASED)
					tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_RELEASE, ev.x, ev.y);
				else if (ev.bstate & BUTTON1_CLICKED)
					tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_CLICK, ev.x, ev.y);
				else if (ev.bstate & REPORT_MOUSE_POSITION)
					tui_widget_handle_mouse((tui_widget *)win, TUI_MOUSE_EVENT_MOVE, ev.x, ev.y);
			}
			continue;
		}

		tui_widget_handle_key((tui_widget *)win, ch);
	}

	tui_backend_disable_mouse();
	tui_widget_destroy((tui_widget *)win);
	tui_backend_canvas_free(canvas);
	endwin();
	return 0;
}
