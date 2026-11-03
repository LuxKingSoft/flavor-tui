/*
 * form.c - Example: Form child_margin, per-widget overrides, and theming.
 *
 * Demonstrates:
 *   - flv_form_config(f, child_margin, spacing): `child_margin` is a
 *     uniform default margin applied to all four sides of every child.
 *     Default is 0, so without configuring it each child only has the
 *     margin it sets itself.
 *   - Per-child overrides: setting a child's own margin field
 *     overrides `child_margin` on that side (any non-zero field wins;
 *     zero falls back to the default).
 *   - The difference between child_margin = 1 (left form) and the
 *     default child_margin = 0 (right form).
 *   - Theming and stretching, unchanged from before.
 *   - Native focus events: on_focus_in / on_focus_out update the
 *     window title as focus moves between children.
 *   - Disabled state: F2 toggles the Save button. The button uses a
 *     custom disabled theme (dark gray + DIM) instead of the default
 *     "normal style + DIM".
 *
 * Note that the form itself no longer applies any internal padding.
 * Spacing between the border and the children is entirely the job of
 * `child_margin` and the children's own margins.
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

static void on_submit(flv_widget *self, void *user)
{
	flv_inputarea *ia = (flv_inputarea *)user;
	(void)self;
	flv_inputarea_set_text(ia, "");
}

static void apply_form_theme(flv_form *f, int normal_c, int hover_c, int focus_c)
{
	f->base.theme.normal.border  = flv_border_single();
	f->base.theme.normal.border_color = flv_style_make(normal_c, FLV_COLOR_DEFAULT, 0);
	f->base.theme.normal.bg      = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, 0);

	f->base.theme.hover.border   = flv_border_single();
	f->base.theme.hover.border_color  = flv_style_make(hover_c, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	f->base.theme.hover.bg       = flv_style_make(FLV_COLOR_DEFAULT, 8, 0);

	f->base.theme.focused.border = flv_border_double();
	f->base.theme.focused.border_color = flv_style_make(focus_c, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	f->base.theme.focused.bg     = flv_style_make(FLV_COLOR_DEFAULT, 4, 0);
}

/* Helper to set margin on all four sides of a widget. */
static void set_margin(flv_widget *w, int t, int r, int b, int l)
{
	w->margin.top    = t;
	w->margin.right  = r;
	w->margin.bottom = b;
	w->margin.left   = l;
}

/* Focus callbacks: show which input/button owns focus in the title. */
static void on_input_focus_in(flv_widget *self, void *user)
{
	flv_window *win = (flv_window *)user;
	flv_inputarea *ia = (flv_inputarea *)self;
	char title[128];

	snprintf(title, sizeof(title), "Focus: %s",
			 flv_inputarea_get_text(ia));
	flv_window_set_border(win, flv_border_double(), flv_style_default(), title);
}

static void on_button_focus_in(flv_widget *self, void *user)
{
	flv_window *win = (flv_window *)user;
	flv_button *b = (flv_button *)self;
	char title[128];

	snprintf(title, sizeof(title), "Focus: %s", b->label);
	flv_window_set_border(win, flv_border_double(), flv_style_default(), title);
}

static void on_focus_out(flv_widget *self, void *user)
{
	(void)self;
	flv_window *win = (flv_window *)user;
	flv_window_set_border(win, flv_border_double(), flv_style_default(),
						  "Focus: (none)");
}

int main(void)
{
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
	flv_window_set_border(win, flv_border_double(), flv_style_default(),
						  "Form child_margin & overrides (F2 toggles Save)");
	win->focused_index = 0;

	/* Single horizontal layout holding two forms */
	flv_layout *layout = flv_layout_new(FLV_LAYOUT_HORIZONTAL);
	flv_layout_config(layout, /*child_margin=*/1, /*spacing=*/0);
	flv_window_add_child(win, (flv_widget *)layout);

	/* ---- LEFT FORM: uniform default child margin (child_margin = 1) ---- */
	flv_form *form_left = flv_form_new();
	flv_form_config(form_left, /*child_margin=*/1, /*spacing=*/0);
	flv_form_set_stretch(form_left, 1);
	apply_form_theme(form_left, 2, 3, 6);

	for (int i = 0; i < 6; i++)
	{
		char label[64];
		snprintf(label, sizeof(label), "Left %d", i);
		flv_inputarea *ia = flv_inputarea_new(10);
		flv_inputarea_set_text(ia, label);
		ia->base.rect.h = 1;

		/*
		 * One child overrides only the LEFT margin. The other three
		 * sides stay at 0 -> they fall back to child_margin (1).
		 * Effective margin of this child: top=1, right=1, bottom=1,
		 * left=4.
		 */
		if (i == 2) set_margin(&ia->base, 0, 0, 0, 4);

		/* Focus events. */
		ia->base.on_focus_in = on_input_focus_in;
		ia->base.on_focus_in_user = win;
		ia->base.on_focus_out = on_focus_out;
		ia->base.on_focus_out_user = win;

		flv_form_add(form_left, (flv_widget *)ia);
	}

	flv_button *btn_save = flv_button_new("Save", on_submit, NULL);
	flv_button_set_size(btn_save, 10, 3);

	/* Focus events. */
	btn_save->base.on_focus_in = on_button_focus_in;
	btn_save->base.on_focus_in_user = win;
	btn_save->base.on_focus_out = on_focus_out;
	btn_save->base.on_focus_out_user = win;

	/*
	 * Custom disabled style: dark gray background, dim border.
	 * The default would be "normal style + DIM"; this shows how to
	 * override theme.disabled directly.
	 */
	btn_save->base.theme.disabled = btn_save->base.theme.normal;
	btn_save->base.theme.disabled.bg = flv_style_make(8, 0, FLV_ATTR_DIM);
	btn_save->base.theme.disabled.border_color =
	flv_style_make(8, FLV_COLOR_DEFAULT, FLV_ATTR_DIM);
	btn_save->base.theme.disabled.border = flv_border_single();

	/* No explicit margin -> gets child_margin (1) on all four sides. */
	flv_form_add(form_left, (flv_widget *)btn_save);
	flv_layout_add(layout, (flv_widget *)form_left);

	/* ---- RIGHT FORM: default child_margin = 0, children set their own ---- */
	flv_form *form_right = flv_form_new();
	flv_form_config(form_right, /*child_margin=*/0, /*spacing=*/1);
	flv_form_set_stretch(form_right, 1);
	apply_form_theme(form_right, 5, 3, 1);

	for (int i = 0; i < 5; i++)
	{
		char label[64];
		snprintf(label, sizeof(label), "Right %d", i);
		flv_inputarea *ia = flv_inputarea_new(10);
		flv_inputarea_set_text(ia, label);
		ia->base.rect.h = 1;
		/*
		 * With child_margin = 0, the default on each side is 0. We
		 * give each child a left margin that varies (1..3) and a
		 * right margin of 1 so the text does not touch the border.
		 * Top/bottom remain 0, so vertical separation comes only
		 * from `spacing`.
		 */
		set_margin(&ia->base, 0, 1, 0, 1 + (i % 3));

		/* Focus events. */
		ia->base.on_focus_in = on_input_focus_in;
		ia->base.on_focus_in_user = win;
		ia->base.on_focus_out = on_focus_out;
		ia->base.on_focus_out_user = win;

		flv_form_add(form_right, (flv_widget *)ia);
	}

	flv_button *btn_ok = flv_button_new("OK", on_submit, NULL);
	flv_button_set_size(btn_ok, 10, 3);

	/* Focus events. */
	btn_ok->base.on_focus_in = on_button_focus_in;
	btn_ok->base.on_focus_in_user = win;
	btn_ok->base.on_focus_out = on_focus_out;
	btn_ok->base.on_focus_out_user = win;

	/* Asymmetric explicit margin to show per-side configuration. */
	set_margin(&btn_ok->base, 1, 0, 0, 1);
	flv_form_add(form_right, (flv_widget *)btn_ok);

	flv_layout_add(layout, (flv_widget *)form_right);

	/* Focus setup */
	layout->focused_index = 0;
	form_left->focused_index = 0;
	flv_widget_set_focused((flv_widget *)form_left, 1);
	flv_widget_set_focused(form_left->children[0], 1);

	int save_disabled = 0;
	int running = 1;
	while (running)
	{
		erase();
		flv_widget_draw((flv_widget *)win, canvas);
		refresh();

		int ch = getch();
		if (ch == 27)
		{
			running = 0;
			continue;
		}

		/* F2 toggles the Save button's disabled state. */
		if (ch == KEY_F(2))
		{
			save_disabled = !save_disabled;
			flv_widget_set_enabled((flv_widget *)btn_save,
								   save_disabled ? 0 : 1);

			char title[128];
			snprintf(title, sizeof(title), "Save %s (F2)",
					 save_disabled ? "disabled" : "enabled");
			flv_window_set_border(win, flv_border_double(),
								  flv_style_default(), title);
			continue;
		}

		if (ch == KEY_MOUSE)
		{
			MEVENT ev;
			if (getmouse(&ev) == OK)
			{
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

		flv_widget_handle_key((flv_widget *)win, ch);
	}

	flv_backend_disable_mouse();
	flv_widget_destroy((flv_widget *)win);
	flv_backend_canvas_free(canvas);
	endwin();
	return 0;
}
