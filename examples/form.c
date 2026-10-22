/*
 * form.c - Example: Data entry form with scrolling, colors, and borders.
 */

/*
 * TODO: No SE ESTA RESPETANDO EL WIDTH Y EL HEIGHT MAS O MENOS (DADO QUE ES UNA TUI, LOS INPUTAREA SOLO PUEDEN TENER UNA FILA EN SU INTERIOR, PORQUE NO ADMITEN  \N  ETC COMO PARA PASAR A LA LINEA DE ABAJO, ASI QUE ASI ESTA BIEN, SIN EMBARGO, SI DEBE RESPECTAR EL WIDTH, QUE SE LE PASA (ACTUALMENTE SE DIBUJA UN INPUTAREA A todo O ANCHO DE LA PANTALLA)). LO MISMO ESTA OCURRIENDO CON EL BUTTON (EL CUAL SI PUEDE TENER EL WIDTH Y HEIGHT QUE EL USUARIO DECIDA (EL CUAL SE CUENTAN LOS ESPACIOS DENTRO DEL CUADRADO, O SEA, NO CUENTAN LAS DOS FILAS Y COLUMNAS DE LOS BORDES, QUE PUEDEN O NO SER AGREGADOS (ESTO ES PARA TODOS LOS WIDGETS EN GENERAL), ADEMAS, NO SE LE ESTA APLICANDO CREO QUE BORDE (DANDO LA OPCION DE APLICARLO Y QUE SE VEA EN DICHO CASO, HAY UN PROBLEMA AHORA CON EL ONHOVER, ONCLICK, ETC, SOLO SE VE E ONHOVER)).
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

static void on_submit(void *user) {
	flv_inputarea *ia = (flv_inputarea *)user;
	flv_inputarea_set_text(ia, "");
}

int main(void) {
	setlocale(LC_ALL, "");

	initscr();
	cbreak();
	noecho();
	keypad(stdscr, TRUE);
	curs_set(0);

	flv_backend_init();
	flv_backend_enable_mouse();

	flv_canvas *canvas = flv_backend_canvas_from_window(stdscr, flv_rect_make(0, 0, COLS, LINES));

	flv_window *win = flv_window_new();
	win->base.rect = flv_rect_make(2, 2, COLS - 4, LINES - 4);
	flv_window_set_border(win, flv_border_double(), flv_style_default(), "Scrolling Form");
	win->focused_index = 0;

	flv_form *form = flv_form_new();
	flv_form_config(form, 1, 1);

	/*
	 * Simple input without border.
	 */
	flv_inputarea *input1 = flv_inputarea_new(30);
	flv_inputarea_set_text(input1, "No border (hover/focus)");
	input1->base.rect.h = 1;
	flv_form_add(form, (flv_widget *)input1);

	/*
	 * Rounded border, cyan inactive, green on hover, yellow on focus.
	 */
	flv_inputarea *input2 = flv_inputarea_new(30);
	flv_inputarea_set_text(input2, "Rounded border");
	input2->base.rect.h = 3;

	input2->base.theme.normal.border   = flv_border_rounded();
	input2->base.theme.normal.border_color = flv_style_make(2, FLV_COLOR_DEFAULT, 0); /* Cyan */
	input2->base.theme.normal.bg       = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	input2->base.theme.hover.border    = flv_border_rounded();
	input2->base.theme.hover.border_color = flv_style_make(2, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD); /* Green */
	input2->base.theme.hover.bg        = flv_style_make(FLV_COLOR_DEFAULT, 8, 0); /* Dark grey bg */

	input2->base.theme.focused.border  = flv_border_rounded();
	input2->base.theme.focused.border_color = flv_style_make(3, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD); /* Yellow */
	input2->base.theme.focused.bg      = flv_style_make(15, 4, FLV_ATTR_BOLD); /* White on blue */

	flv_form_add(form, (flv_widget *)input2);

	/*
	 * Double border, red on hover, magenta on focus.
	 */
	flv_inputarea *input3 = flv_inputarea_new(10);
	flv_inputarea_set_text(input3, "Double border");
	input3->base.rect.h = 3;

	input3->base.theme.normal.border   = flv_border_double();
	input3->base.theme.normal.border_color = flv_style_make(7, FLV_COLOR_DEFAULT, 0); /* White */
	input3->base.theme.normal.bg       = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	input3->base.theme.hover.border    = flv_border_double();
	input3->base.theme.hover.border_color = flv_style_make(1, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD); /* Red */
	input3->base.theme.hover.bg        = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	input3->base.theme.focused.border  = flv_border_double();
	input3->base.theme.focused.border_color = flv_style_make(5, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD); /* Magenta */
	input3->base.theme.focused.bg      = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	flv_form_add(form, (flv_widget *)input3);

	/*
	 * Filler inputs to demonstrate scrolling.
	 */
	for (int i = 4; i <= 15; i++) {
		char label[64];
		snprintf(label, sizeof(label), "Filler input %d", i);
		flv_inputarea *ia = flv_inputarea_new(10);
		flv_inputarea_set_text(ia, label);
		ia->base.rect.h = 1;
		flv_form_add(form, (flv_widget *)ia);
	}

	/*
	 * Submit button at the bottom.
	 */
	flv_button *btn = flv_button_new("Submit", on_submit, input1);
	flv_button_set_size(btn, 10, 3);
	flv_form_add(form, (flv_widget *)btn);
	btn->base.theme.hover.border    = flv_border_double();
	btn->base.theme.hover.border_color = flv_style_make(1, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD); /* Red */

	flv_window_add_child(win, (flv_widget *)form);

	int running = 1;
	while (running) {
		erase();
		flv_widget_draw((flv_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 27) { running = 0; continue; }

		if (ch == KEY_MOUSE) {
			MEVENT ev;
			if (getmouse(&ev) == OK) {
				if (ev.bstate & BUTTON1_PRESSED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_PRESS, ev.x, ev.y);
				else if (ev.bstate & BUTTON1_RELEASED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_RELEASE, ev.x, ev.y);
				else if (ev.bstate & BUTTON1_CLICKED)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_CLICK, ev.x, ev.y);
				else if (ev.bstate & REPORT_MOUSE_POSITION)
					flv_widget_handle_mouse((flv_widget *)win, FLV_MOUSE_EVENT_MOVE, ev.x, ev.y);
			}
			continue;
		}

		flv_widget_handle_key((flv_widget *)win, ch);
	}

	flv_backend_disable_mouse();
	flv_widget_destroy((flv_widget *)win);
	flv_backend_canvas_free(canvas);
	endwin();

	return 0;
}
