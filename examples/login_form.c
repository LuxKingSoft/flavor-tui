#include "core/flv.h"
#include "core/validity.h"
#include "widget/window.h"
#include "widget/form.h"
#include "widget/layout.h"
#include "widget/text.h"
#include "widget/textbox.h"
#include "widget/button.h"
#include "event/keys.h"

#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ================================================================== */
/*  Constants                                                          */
/* ================================================================== */

#define COLOR_DEFAULT  FLV_COLOR_DEFAULT
#define COLOR_ERROR    1
#define COLOR_OK       2

/* ================================================================== */
/*  State                                                              */
/* ================================================================== */

static flv_layout  *g_row_user;
static flv_layout  *g_row_email;
static flv_layout  *g_row_pass;
static flv_textbox *g_username;
static flv_textbox *g_email;
static flv_textbox *g_password;
static flv_text    *g_status;

static int g_submitted = 0;

/* ================================================================== */
/*  Visual feedback                                                    */
/* ================================================================== */

static void paint_field(flv_textbox *tb, int valid)
{
	int color = valid ? COLOR_DEFAULT : COLOR_ERROR;
	flv_style border = flv_style_make(color, COLOR_DEFAULT, 0);
	tb->base.theme.normal.border_color = border;
	tb->base.theme.hover.border_color  = border;
	tb->base.theme.focus.border_color  = border;
}

static int validate_and_paint(void)
{
	int invalid = 0;
	flv_validity_result v;

	v = flv_textbox_check_validity(g_username);
	paint_field(g_username, flv_validity_is_valid(&v));
	if (!flv_validity_is_valid(&v)) invalid++;

	v = flv_textbox_check_validity(g_email);
	paint_field(g_email, flv_validity_is_valid(&v));
	if (!flv_validity_is_valid(&v)) invalid++;

	v = flv_textbox_check_validity(g_password);
	paint_field(g_password, flv_validity_is_valid(&v));
	if (!flv_validity_is_valid(&v)) invalid++;

	return invalid;
}

static void set_status(const char *msg, int color)
{
	flv_text_set_text(g_status, msg);
	g_status->base.theme.normal.bg.fg = color;
}

/* ================================================================== */
/*  Callbacks                                                          */
/* ================================================================== */

static void on_field_change(flv_widget *self, void *user)
{
	(void)user;
	if (!g_submitted) return;
	flv_textbox *tb = (flv_textbox *)self;
	flv_validity_result v = flv_textbox_check_validity(tb);
	paint_field(tb, flv_validity_is_valid(&v));
}

static void on_submit(flv_widget *self, void *user)
{
	(void)self;
	flv_form *form = (flv_form *)user;
	g_submitted = 1;

	int invalid = validate_and_paint();
	if (invalid > 0)
	{
		char buf[64];
		snprintf(buf, sizeof(buf),
				 "✗ %d field%s need%s attention",
		   invalid,
		   invalid == 1 ? "" : "s",
		   invalid == 1 ? "s" : "");
		set_status(buf, COLOR_ERROR);

		/*
		 * The textboxes live inside horizontal layouts. Before
		 * the focus_child hook, this call found the invalid field
		 * (recursive find works) but could not focus it because
		 * it was not a direct child of the form. With the hook +
		 * flv_widget_focus_path it now walks form > layout >
		 * textbox and focuses the leaf correctly.
		 */
		flv_form_report_validity(form);
		return;
	}

	set_status("✓ Login submitted (demo) — press ESC to quit", COLOR_OK);
}

static flv_error username_validator(flv_textbox *tb,
									const char *text,
									const char **out_msg,
									void *user)
{
	(void)tb; (void)user;
	for (const char *p = text; *p; p++)
	{
		char c = *p;
		if (!((c >= 'A' && c <= 'Z') ||
			(c >= 'a' && c <= 'z') ||
			(c >= '0' && c <= '9') ||
			c == '_'))
		{
			if (out_msg) *out_msg = "Only letters, digits, and _ are allowed";
			return FLV_INVALID_ARG;
		}
	}
	return FLV_OK;
}

/* ================================================================== */
/*  Helpers                                                            */
/* ================================================================== */

/*
 * make_field_row - Create a horizontal row for label + input.
 *
 * Height 3 to fit a bordered textbox. stretch_width = 0 means each
 * child keeps its own size and alignment; the row does NOT stretch
 * both children to fill, it just splits the available width evenly
 * (that's how flv_layout works for HORIZONTAL, the cross-axis flag
 * affects height, not width).
 */
static flv_layout *make_field_row(void)
{
	flv_layout *row = flv_layout_new(FLV_LAYOUT_HORIZONTAL);
	row->base.rect.h = 3;
	flv_layout_set_stretch(row, 0);
	flv_layout_config(row, 0, 1);
	return row;
}

/*
 * make_label - Create a vertically centered, bold label for a row.
 *
 * tab_stop = 0 (the flv_text default) is what keeps Tab navigation
 * skipping labels. layout_focus_first must respect that flag (see
 * the fix at the bottom of this file's notes).
 */
static flv_text *make_label(const char *text)
{
	flv_text *t = flv_text_new(text);
	t->base.rect.h = 1;
	t->base.align  = FLV_ALIGN_MIDDLE;
	t->base.theme.normal.bg =
	flv_style_make(15, FLV_COLOR_TRANSPARENT, FLV_ATTR_BOLD);
	return t;
}

/* ================================================================== */
/*  Main                                                               */
/* ================================================================== */

int main(void)
{
	setlocale(LC_ALL, "");
	flv_init();

	int w, h;
	flv_get_size(&w, &h);
	flv_canvas *canvas = flv_canvas_new(w, h);

	flv_window *win = flv_window_new();
	win->base.rect = flv_rect_make(2, 1, 54, 20);
	flv_window_set_border(win, flv_border_double(), flv_style_default(),
						  "Login — [Tab] move · [Enter] submit · [ESC] exit");
	flv_window_set_hide_top_line(win, 1);
	flv_window_set_screen_rect(win, flv_rect_make(0, 0, w, h));

	flv_form *form = flv_form_new();
	form->base.rect = flv_window_content_rect(win);
	flv_form_config(form, 0, 0);
	flv_form_set_wrap_focus(form, 1);
	form->base.theme.normal.bg = flv_style_make(15, 4, 0);

	/* --- Username row ------------------------------------------ */
	g_row_user = make_field_row();
	flv_layout_add(g_row_user, (flv_widget *)make_label("Username:"));

	g_username = flv_textbox_new(25, 3,
								 FLV_TEXTBOX_SINGLE_LINE |
								 FLV_TEXTBOX_VERTICAL_CENTER);
	flv_textbox_set_required(g_username,  1);
	flv_textbox_set_minlength(g_username, 3);
	flv_textbox_set_maxlength(g_username, 20);
	if (flv_textbox_set_pattern_str(g_username, "^[A-Za-z0-9_]+$") != FLV_OK)
		flv_textbox_set_validator(g_username, username_validator, NULL);
	g_username->base.on_content_change = on_field_change;
	flv_layout_add(g_row_user, (flv_widget *)g_username);
	flv_form_add(form, (flv_widget *)g_row_user);

	/* --- Email row --------------------------------------------- */
	g_row_email = make_field_row();
	flv_layout_add(g_row_email, (flv_widget *)make_label("Email:"));

	g_email = flv_textbox_new(25, 3,
							  FLV_TEXTBOX_SINGLE_LINE |
							  FLV_TEXTBOX_VERTICAL_CENTER);
	flv_textbox_set_required(g_email, 1);
	flv_textbox_set_input_type(g_email, FLV_TEXTBOX_TYPE_EMAIL);
	g_email->base.on_content_change = on_field_change;
	flv_layout_add(g_row_email, (flv_widget *)g_email);
	flv_form_add(form, (flv_widget *)g_row_email);

	/* --- Password row ------------------------------------------ */
	g_row_pass = make_field_row();
	flv_layout_add(g_row_pass, (flv_widget *)make_label("Password:"));

	g_password = flv_textbox_new(25, 3,
								 FLV_TEXTBOX_SINGLE_LINE |
								 FLV_TEXTBOX_VERTICAL_CENTER);
	flv_textbox_set_required(g_password, 1);
	flv_textbox_set_input_type(g_password, FLV_TEXTBOX_TYPE_PASSWORD);
	g_password->base.on_content_change = on_field_change;
	flv_layout_add(g_row_pass, (flv_widget *)g_password);
	flv_form_add(form, (flv_widget *)g_row_pass);

	/* --- Status line ------------------------------------------- */
	g_status = flv_text_new("");
	g_status->base.rect.h = 1;
	g_status->base.theme.normal.bg =
	flv_style_make(COLOR_DEFAULT, FLV_COLOR_TRANSPARENT, 0);
	flv_form_add(form, (flv_widget *)g_status);

	/* --- Submit ------------------------------------------------ */
	flv_button *submit = flv_button_new("Log in", on_submit, form);
	flv_button_set_size(submit, 12, 3);
	flv_form_add(form, (flv_widget *)submit);

	/* --- Setup ------------------------------------------------- */
	flv_window_add_child(win, (flv_widget *)form);
	flv_widget_set_focused((flv_widget *)win, 1);

	/* --- Main loop --------------------------------------------- */
	int running = 1;
	while (running)
	{
		flv_canvas_fill(canvas, flv_rect_make(0, 0, w, h), ' ',
						flv_style_default());
		flv_widget_draw((flv_widget *)win, canvas);
		flv_render(canvas);

		flv_event ev;
		flv_wait_event(&ev);

		if (ev.type == FLV_EV_KEY)
		{
			if (ev.key == FLV_KEY_ESC) { running = 0; continue; }
			flv_widget_handle_key((flv_widget *)win, ev.key);
		}
		else if (ev.type == FLV_EV_MOUSE)
		{
			flv_widget_handle_mouse((flv_widget *)win, ev.mouse_ev,
									ev.mouse_x, ev.mouse_y);
		}

		flv_widget_tick((flv_widget *)win);
	}

	/* --- Cleanup ----------------------------------------------- */
	flv_widget_destroy((flv_widget *)win);
	flv_widget_destroy((flv_widget *)form);

	flv_widget_destroy((flv_widget *)submit);
	flv_widget_destroy((flv_widget *)g_status);
	flv_widget_destroy((flv_widget *)g_password);
	flv_widget_destroy((flv_widget *)g_email);
	flv_widget_destroy((flv_widget *)g_username);
	flv_widget_destroy((flv_widget *)g_row_pass);
	flv_widget_destroy((flv_widget *)g_row_email);
	flv_widget_destroy((flv_widget *)g_row_user);
	/* Labels are still inline (leak harmlessly at exit). In a real
	 * app, store them and destroy them here like the layouts. */

	flv_canvas_free(canvas);
	flv_shutdown();
	return 0;
}
