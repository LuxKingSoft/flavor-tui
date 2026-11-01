/*
 * form.c - Example: Two themable forms with scrolling.
 */

#include "widget/border.h"
#include "widget/window.h"
#include "widget/layout.h"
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

static void apply_form_theme(flv_form *f, int normal_color, int hover_color, int focus_color) {
	f->base.theme.normal.border  = flv_border_single();
	f->base.theme.normal.border_color = flv_style_make(normal_color, FLV_COLOR_DEFAULT, 0);
	f->base.theme.normal.bg      = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	f->base.theme.hover.border   = flv_border_single();
	f->base.theme.hover.border_color  = flv_style_make(hover_color, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	f->base.theme.hover.bg       = flv_style_make(FLV_COLOR_DEFAULT, 8, 0); /* dark grey bg */

	f->base.theme.focused.border = flv_border_double();
	f->base.theme.focused.border_color = flv_style_make(focus_color, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	f->base.theme.focused.bg     = flv_style_make(FLV_COLOR_DEFAULT, 4, 0); /* blue bg */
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
	win->base.rect = flv_rect_make(1, 1, COLS - 2, LINES - 2);
	flv_window_set_border(win, flv_border_double(), flv_style_default(), "Form Theming Example");
	win->focused_index = 0;

	flv_layout *layout = flv_layout_new(FLV_LAYOUT_HORIZONTAL);
	flv_layout_config(layout, 1, 2);
	flv_window_add_child(win, (flv_widget *)layout);

	/* ---- LEFT FORM: Stretched ---- */
	flv_form *form_left = flv_form_new();
	flv_form_config(form_left, 1, 1);
	flv_form_set_stretch(form_left, 1, FLV_ALIGN_LEFT);
	apply_form_theme(form_left, 2, 3, 6); /* normal green, hover yellow, focus cyan */

	for (int i = 0; i < 8; i++) {
		char label[64];
		snprintf(label, sizeof(label), "Left input %d", i);
		flv_inputarea *ia = flv_inputarea_new(10);
		flv_inputarea_set_text(ia, label);
		ia->base.rect.h = 1;
		flv_form_add(form_left, (flv_widget *)ia);
	}

	flv_button *btn_save = flv_button_new("Save", on_submit, NULL);
	flv_button_set_size(btn_save, 10, 3);
	flv_form_add(form_left, (flv_widget *)btn_save);

	flv_button *btn_clear = flv_button_new("Clear", on_submit, NULL);
	flv_button_set_size(btn_clear, 10, 3);
	flv_form_add(form_left, (flv_widget *)btn_clear);

	flv_button *btn_reset = flv_button_new("Reset", on_submit, NULL);
	flv_button_set_size(btn_reset, 10, 3);
	flv_form_add(form_left, (flv_widget *)btn_reset);

	flv_layout_add(layout, (flv_widget *)form_left);

	/* ---- RIGHT FORM: Fixed Width & Centered ---- */
	flv_form *form_right = flv_form_new();
	flv_form_config(form_right, 1, 1);
	flv_form_set_stretch(form_right, 0, FLV_ALIGN_CENTER);
	apply_form_theme(form_right, 5, 3, 1); /* normal magenta, hover yellow, focus red */

	for (int i = 0; i < 6; i++) {
		char label[64];
		snprintf(label, sizeof(label), "Right input %d", i);
		flv_inputarea *ia = flv_inputarea_new(20 - (i * 2));
		flv_inputarea_set_text(ia, label);
		ia->base.rect.h = 1;
		flv_form_add(form_right, (flv_widget *)ia);
	}

	flv_button *btn_ok = flv_button_new("OK", on_submit, NULL);
	flv_button_set_size(btn_ok, 10, 3);
	flv_form_add(form_right, (flv_widget *)btn_ok);

	flv_button *btn_cancel = flv_button_new("Cancel", on_submit, NULL);
	flv_button_set_size(btn_cancel, 10, 3);
	flv_form_add(form_right, (flv_widget *)btn_cancel);

	flv_layout_add(layout, (flv_widget *)form_right);

	/* Initial focus setup */
	layout->focused_index = 0;
	form_left->focused_index = 0;
	form_left->base.focused = 1;
	form_left->children[0]->focused = 1;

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
