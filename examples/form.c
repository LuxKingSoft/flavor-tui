#include "core/flv.h"
#include "widget/border.h"
#include "widget/window.h"
#include "widget/layout.h"
#include "widget/form.h"
#include "widget/textbox.h"
#include "widget/button.h"
#include "event/keys.h"

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void on_submit(flv_widget *self, void *user)
{
	flv_textbox *tb = (flv_textbox *)user;
	(void)self;
	if (tb) flv_textbox_set_text(tb, "");
}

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

static void apply_left_textbox_theme(flv_textbox *tb)
{
	tb->base.theme.normal.border  = flv_border_single();
	tb->base.theme.normal.border_color = flv_style_make(2, FLV_COLOR_DEFAULT, 0); /* Green */
	tb->base.theme.normal.bg      = flv_style_make(15, 0, 0); /* White on Black */

	tb->base.theme.hover.border   = flv_border_double();
	tb->base.theme.hover.border_color  = flv_style_make(3, FLV_COLOR_DEFAULT, 0); /* Yellow */
	tb->base.theme.hover.bg       = flv_style_make(15, 8, 0); /* White on Dark Gray */

	tb->base.theme.focused.border = flv_border_heavy();
	tb->base.theme.focused.border_color = flv_style_make(6, FLV_COLOR_DEFAULT, 0); /* Cyan */
	tb->base.theme.focused.bg     = flv_style_make(0, 11, 0); /* Black on Bright Yellow */
}

static void apply_right_textbox_theme(flv_textbox *tb)
{
	tb->base.theme.normal.border  = flv_border_single();
	tb->base.theme.normal.border_color = flv_style_make(5, FLV_COLOR_DEFAULT, 0); /* Magenta */
	tb->base.theme.normal.bg      = flv_style_make(15, 0, 0); /* White on Black */

	tb->base.theme.hover.border   = flv_border_double();
	tb->base.theme.hover.border_color  = flv_style_make(3, FLV_COLOR_DEFAULT, 0); /* Yellow */
	tb->base.theme.hover.bg       = flv_style_make(15, 8, 0); /* White on Dark Gray */

	tb->base.theme.focused.border = flv_border_heavy();
	tb->base.theme.focused.border_color = flv_style_make(1, FLV_COLOR_DEFAULT, 0); /* Red */
	tb->base.theme.focused.bg     = flv_style_make(15, 1, 0); /* White on Red */
}

static void set_margin(flv_widget *w, int t, int r, int b, int l)
{
	w->margin.top    = t;
	w->margin.right  = r;
	w->margin.bottom = b;
	w->margin.left   = l;
}

static void on_input_focus_in(flv_widget *self, void *user)
{
	flv_window *win = (flv_window *)user;
	flv_textbox *tb = (flv_textbox *)self;
	char title[128];
	snprintf(title, sizeof(title), "Focus: %s", flv_textbox_get_text(tb));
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
	flv_window_set_border(win, flv_border_double(), flv_style_default(), "Focus: (none)");
}

int main(void)
{
	setlocale(LC_ALL, "");
	flv_init();

	int w, h;
	flv_get_size(&w, &h);
	flv_canvas *canvas = flv_canvas_new(w, h);

	/* Change default Tab by F1 and Shift-Tab by F3 */
	flv_global_keys.focus_next = FLV_KEY_F(1);
	flv_global_keys.focus_prev = FLV_KEY_F(3);

	flv_window *win = flv_window_new();
	win->base.rect = flv_rect_make(1, 1, w - 2, h - 2);
	flv_window_set_border(win, flv_border_double(), flv_style_default(), "Form child_margin & overrides (F2 toggles Save)");
	win->focused_index = 0;

	flv_layout *layout = flv_layout_new(FLV_LAYOUT_HORIZONTAL);
	flv_layout_config(layout, 1, 0);
	flv_window_add_child(win, (flv_widget *)layout);

	flv_textbox *first_left_tb = NULL;
	flv_textbox *first_right_tb = NULL;

	flv_form *form_left = flv_form_new();
	flv_form_config(form_left, 1, 1);
	flv_form_set_stretch(form_left, 1);
	apply_form_theme(form_left, 2, 3, 6);


	for (int i = 0; i < 6; i++)
	{
		char label[120];
		/* Add text with accent, etc */
		snprintf(label, sizeof(label), "Left %d  Español: ñ Ñ á é í ó ú", i);
		flv_textbox *tb = flv_textbox_new(30, 3, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);

		apply_left_textbox_theme(tb);
		flv_textbox_set_text(tb, label); // Set text AFTER applying theme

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
	btn_save->base.theme.disabled.border_color = flv_style_make(8, FLV_COLOR_DEFAULT, FLV_ATTR_DIM);
	btn_save->base.theme.disabled.border = flv_border_single();

	flv_form_add(form_left, (flv_widget *)btn_save);
	flv_layout_add(layout, (flv_widget *)form_left);

	flv_form *form_right = flv_form_new();
	flv_form_config(form_right, 0, 1);
	flv_form_set_stretch(form_right, 1);
	apply_form_theme(form_right, 5, 3, 1);

	for (int i = 0; i < 5; i++)
	{
		char label[64];
		snprintf(label, sizeof(label), "Right %d", i);
		flv_textbox *tb = flv_textbox_new(10, 3, FLV_TEXTBOX_SINGLE_LINE | FLV_TEXTBOX_VERTICAL_CENTER);

		apply_right_textbox_theme(tb);
		flv_textbox_set_text(tb, label); // Set text AFTER applying theme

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

	layout->focused_index = 0;
	form_left->focused_index = 0;
	flv_widget_set_focused((flv_widget *)win, 1);

	int save_disabled = 0;

	int running      = 1;
	int needs_redraw = 1;

	while (running)
	{
		flv_canvas_fill(canvas, flv_canvas_rect(canvas), ' ', flv_style_default());
		flv_widget_draw((flv_widget *)win, canvas);
		flv_render(canvas);

		/* Poll with 16ms timeout so flash timers advance. */
		flv_event ev;
		while (flv_wait_event_timeout(&ev, 16))
		{

			needs_redraw = 1;
			if (ev.type == FLV_EV_KEY)
			{
				int ch = ev.key;
				if (ch == FLV_KEY_F(4)) { running = 0; continue; }
				if (ch == FLV_KEY_ALT('c'))
				{
					/* Do something when Alt+C is pressed */
					flv_window_set_border(win, flv_border_double(), flv_style_default(),
										  "¡Has presionado ALT+C!");
					continue;
				}
				if (ch == FLV_KEY_F(2))
				{
					save_disabled = !save_disabled;
					flv_widget_set_enabled((flv_widget *)btn_save, save_disabled ? 0 : 1);
					char title[128];
					snprintf(title, sizeof(title), "Save %s (F2)",
							 save_disabled ? "disabled" : "enabled");
					flv_window_set_border(win, flv_border_double(), flv_style_default(), title);
					continue;
				}
				flv_widget_handle_key((flv_widget *)win, ch);
			}
			else if (ev.type == FLV_EV_MOUSE)
			{
				flv_widget_handle_mouse((flv_widget *)win, ev.mouse_ev, ev.mouse_x, ev.mouse_y);
			}
		}

		if (!running) break;

		/* Tick every flash in the tree (window recurses through layout ->
		 * form → children). */
		if (flv_widget_tick((flv_widget *)win))
			needs_redraw = 1;

		/* Redraw only when something changed. */
		if (needs_redraw)
		{
			flv_canvas_fill(canvas, flv_canvas_rect(canvas), ' ',
							flv_style_default());
			flv_widget_draw((flv_widget *)win, canvas);
			flv_render(canvas);
			needs_redraw = 0;
		}
	}

	flv_widget_destroy((flv_widget *)win);
	flv_widget_destroy((flv_widget *)layout);
	for (int i = 0; i < form_left->nchildren; i++) flv_widget_destroy(form_left->children[i]);
	for (int i = 0; i < form_right->nchildren; i++) flv_widget_destroy(form_right->children[i]);
	flv_widget_destroy((flv_widget *)form_left);
	flv_widget_destroy((flv_widget *)form_right);

	flv_canvas_free(canvas);
	flv_shutdown();
	return 0;
}
