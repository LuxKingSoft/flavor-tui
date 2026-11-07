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
#include "widget/textbox.h"
#include "widget/button.h"
#include "backend/backend_ncurses.h"

#include <ncurses.h>
#include <locale.h>
#include <stdio.h>

/*
 * on_submit - Callback to clear the associated textbox when a button is clicked.
 */
static void on_submit(flv_widget *self, void *user)
{
	flv_textbox *tb = (flv_textbox *)user;
	(void)self;
	if (tb)
	{
		flv_textbox_set_text(tb, "");
	}
}

/*
 * apply_form_theme - Helper to configure the form's border and background styles.
 */
static void apply_form_theme(flv_form *f, int normal_c, int hover_c, int focus_c)
{
	f->base.theme.normal.border  = flv_border_single();
	f->base.theme.normal.border_color = flv_style_make(normal_c, FLV_COLOR_DEFAULT, 0);
	f->base.theme.normal.bg      = flv_style_default(); /* Transparent */

	f->base.theme.hover.border   = flv_border_single();
	f->base.theme.hover.border_color  = flv_style_make(hover_c, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	f->base.theme.hover.bg       = flv_style_default(); /* Transparent */

	f->base.theme.focused.border = flv_border_double();
	f->base.theme.focused.border_color = flv_style_make(focus_c, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	f->base.theme.focused.bg     = flv_style_default(); /* Transparent: do not cover children */
}

/*
 * apply_left_textbox_theme - Applies the green/cyan theme for the left form.
 */
static void apply_left_textbox_theme(flv_textbox *tb)
{
	tb->base.theme.normal.border  = flv_border_single();
	tb->base.theme.normal.border_color = flv_style_make(2, FLV_COLOR_DEFAULT, 0); /* Green */
	tb->base.theme.normal.bg      = flv_style_make(15, 0, 0); /* White text on Black */

	tb->base.theme.hover.border   = flv_border_double();
	tb->base.theme.hover.border_color  = flv_style_make(3, FLV_COLOR_DEFAULT, 0); /* Yellow */
	tb->base.theme.hover.bg       = flv_style_make(15, 8, 0); /* White text on Dark Gray */

	tb->base.theme.focused.border = flv_border_heavy();
	tb->base.theme.focused.border_color = flv_style_make(6, FLV_COLOR_DEFAULT, 0); /* Cyan */
	tb->base.theme.focused.bg     = flv_style_make(0, 11, 0); /* Black text on Bright Yellow */
}

/*
 * apply_right_textbox_theme - Applies the magenta/red theme for the right form.
 */
static void apply_right_textbox_theme(flv_textbox *tb)
{
	tb->base.theme.normal.border  = flv_border_single();
	tb->base.theme.normal.border_color = flv_style_make(5, FLV_COLOR_DEFAULT, 0); /* Magenta */
	tb->base.theme.normal.bg      = flv_style_make(15, 0, 0); /* White text on Black */

	tb->base.theme.hover.border   = flv_border_double();
	tb->base.theme.hover.border_color  = flv_style_make(3, FLV_COLOR_DEFAULT, 0); /* Yellow */
	tb->base.theme.hover.bg       = flv_style_make(15, 8, 0); /* White text on Dark Gray */

	tb->base.theme.focused.border = flv_border_heavy();
	tb->base.theme.focused.border_color = flv_style_make(1, FLV_COLOR_DEFAULT, 0); /* Red */
	tb->base.theme.focused.bg     = flv_style_make(15, 1, 0); /* White text on Red */
}

/*
 * set_margin - Helper to set margin on all four sides of a widget.
 */
static void set_margin(flv_widget *w, int t, int r, int b, int l)
{
	w->margin.top    = t;
	w->margin.right  = r;
	w->margin.bottom = b;
	w->margin.left   = l;
}

/*
 * on_input_focus_in - Show which textbox owns focus in the window title.
 */
static void on_input_focus_in(flv_widget *self, void *user)
{
	flv_window *win = (flv_window *)user;
	flv_textbox *tb = (flv_textbox *)self;
	char title[128];

	snprintf(title, sizeof(title), "Focus: %s", flv_textbox_get_text(tb));
	flv_window_set_border(win, flv_border_double(), flv_style_default(), title);
}

/*
 * on_button_focus_in - Show which button owns focus in the window title.
 */
static void on_button_focus_in(flv_widget *self, void *user)
{
	flv_window *win = (flv_window *)user;
	flv_button *b = (flv_button *)self;
	char title[128];

	snprintf(title, sizeof(title), "Focus: %s", b->label);
	flv_window_set_border(win, flv_border_double(), flv_style_default(), title);
}

/*
 * on_focus_out - Restore the default window title when focus is lost.
 */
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

	flv_textbox *first_left_tb = NULL;
	flv_textbox *first_right_tb = NULL;

	/* ---- LEFT FORM: uniform default child margin (child_margin = 1) ---- */
	flv_form *form_left = flv_form_new();
	flv_form_config(form_left, /*child_margin=*/1, /*spacing=*/1);
	flv_form_set_stretch(form_left, 1);
	apply_form_theme(form_left, 2, 3, 6);

	for (int i = 0; i < 6; i++)
	{
		char label[64];
		snprintf(label, sizeof(label), "Left %d", i);

		/* Height 3 to accommodate the border and 1 line of text */
		flv_textbox *tb = flv_textbox_new(10, 3, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);
		flv_textbox_set_text(tb, label);
		apply_left_textbox_theme(tb);

		if (i == 0) first_left_tb = tb;

		if (i == 2) set_margin(&tb->base, 0, 0, 0, 4);

		tb->base.on_focus_in = on_input_focus_in;
		tb->base.on_focus_in_user = win;
		tb->base.on_focus_out = on_focus_out;
		tb->base.on_focus_out_user = win;

		flv_form_add(form_left, (flv_widget *)tb);
	}

	flv_button *btn_save = flv_button_new("Save", on_submit, first_left_tb);
	flv_button_set_size(btn_save, 10, 3);

	btn_save->base.on_focus_in = on_button_focus_in;
	btn_save->base.on_focus_in_user = win;
	btn_save->base.on_focus_out = on_focus_out;
	btn_save->base.on_focus_out_user = win;

	btn_save->base.theme.disabled = btn_save->base.theme.normal;
	btn_save->base.theme.disabled.bg = flv_style_make(8, 0, FLV_ATTR_DIM);
	btn_save->base.theme.disabled.border_color =
	flv_style_make(8, FLV_COLOR_DEFAULT, FLV_ATTR_DIM);
	btn_save->base.theme.disabled.border = flv_border_single();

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

		flv_textbox *tb = flv_textbox_new(10, 3, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);
		flv_textbox_set_text(tb, label);
		apply_right_textbox_theme(tb);

		if (i == 0) first_right_tb = tb;

		set_margin(&tb->base, 0, 1, 0, 1 + (i % 3));

		tb->base.on_focus_in = on_input_focus_in;
		tb->base.on_focus_in_user = win;
		tb->base.on_focus_out = on_focus_out;
		tb->base.on_focus_out_user = win;

		flv_form_add(form_right, (flv_widget *)tb);
	}

	flv_button *btn_ok = flv_button_new("OK", on_submit, first_right_tb);
	flv_button_set_size(btn_ok, 10, 3);

	btn_ok->base.on_focus_in = on_button_focus_in;
	btn_ok->base.on_focus_in_user = win;
	btn_ok->base.on_focus_out = on_focus_out;
	btn_ok->base.on_focus_out_user = win;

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
	flv_widget_destroy((flv_widget *)layout);

	for (int i = 0; i < form_left->nchildren; i++)
	{
		flv_widget_destroy(form_left->children[i]);
	}
	for (int i = 0; i < form_right->nchildren; i++)
	{
		flv_widget_destroy(form_right->children[i]);
	}

	flv_widget_destroy((flv_widget *)form_left);
	flv_widget_destroy((flv_widget *)form_right);

	flv_backend_canvas_free(canvas);
	endwin();
	return 0;
}
