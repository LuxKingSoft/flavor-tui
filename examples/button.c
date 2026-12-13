#include "core/flv.h"
#include "widget/window.h"
#include "widget/form.h"
#include "widget/layout.h"
#include "widget/text.h"
#include "widget/button.h"
#include "event/keys.h"

#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct {
	flv_button       *btn;
	flv_text         *status;
	uint64_t          busy_until_ms;
	int               had_focus;
	flv_widget_state  saved_disabled;   /* theme.disabled original */
} busy_demo;

static busy_demo g_busy;

static void on_flash_click(flv_widget *self, void *user)
{
	(void)self;
	flv_text *status = (flv_text *)user;
	static int n = 0;
	char buf[64];
	snprintf(buf, sizeof(buf), "Flash demo clicked %d time%s",
			 ++n, (n == 1) ? "" : "s");
	flv_text_set_text(status, buf);
}

static void on_busy_click(flv_widget *self, void *user)
{
	flv_button *btn = (flv_button *)self;
	busy_demo  *d   = (busy_demo *)user;


	d->had_focus = btn->base.focused;
	d->saved_disabled = btn->base.theme.disabled;

	/* Optional: customize the "disabled" look to be brighter than
	 * the default DIM. */
	btn->base.theme.disabled.bg = flv_style_make(0, 3, FLV_ATTR_BOLD);

	flv_widget_set_enabled((flv_widget *)btn, 0);
	flv_button_set_label(btn, "Working...");
	flv_text_set_text(d->status, "Async operation started...");
	d->busy_until_ms = flv_now_ms() + 5000;
}

static flv_text *make_header(const char *text)
{
	flv_text *t = flv_text_new(text);
	t->base.theme.normal.bg =
	flv_style_make(11, FLV_COLOR_TRANSPARENT,
				   FLV_ATTR_BOLD | FLV_ATTR_UNDERLINE);
	return t;
}

static flv_layout *make_row(void)
{
	flv_layout *row = flv_layout_new(FLV_LAYOUT_HORIZONTAL);
	row->base.rect.h = 3;
	flv_layout_set_stretch(row, 0);   /* children keep native size */
	flv_layout_config(row, 1, 1);
	return row;
}

int main(void)
{
	setlocale(LC_ALL, "");
	flv_init();

	int w, h;
	flv_get_size(&w, &h);
	flv_canvas *canvas = flv_canvas_new(w, h);

	flv_window *win = flv_window_new();
	win->base.rect = flv_rect_make(2, 1, w - 4, h - 2);
	flv_window_set_border(win, flv_border_double(), flv_style_default(),
						  "Button showcase — Tab: focus · Enter/Space: click · ESC: exit");
	flv_window_set_hide_top_line(win, 1);
	flv_window_set_screen_rect(win, flv_rect_make(0, 0, w, h));

	flv_form *form = flv_form_new();
	form->base.rect = flv_window_content_rect(win);
	flv_form_config(form, 0, 0);

	/* ============================================================ */
	/*  [1] Sizes                                                   */
	/* ============================================================ */
	flv_form_add(form, (flv_widget *)make_header("[1] Sizes"));

	flv_layout *row1 = make_row();

	flv_button *b_ok = flv_button_new("OK", NULL, NULL);
	flv_button_set_size(b_ok, 6, 3);
	flv_layout_add(row1, (flv_widget *)b_ok);

	flv_button *b_cancel = flv_button_new("Cancel", NULL, NULL);
	flv_button_set_size(b_cancel, 10, 3);
	flv_layout_add(row1, (flv_widget *)b_cancel);

	flv_button *b_submit = flv_button_new("Submit form", NULL, NULL);
	flv_button_set_size(b_submit, 15, 3);
	flv_layout_add(row1, (flv_widget *)b_submit);

	flv_button *b_tall = flv_button_new("Tall", NULL, NULL);
	flv_button_set_size(b_tall, 10, 5);
	flv_layout_add(row1, (flv_widget *)b_tall);

	flv_form_add(form, (flv_widget *)row1);

	/* ============================================================ */
	/*  [2] Border styles                                           */
	/* ============================================================ */
	flv_form_add(form, (flv_widget *)make_header("[2] Border styles"));

	flv_layout *row2 = make_row();

	flv_button *b_none = flv_button_new("No border", NULL, NULL);
	b_none->base.theme.normal.border  = flv_border_none();
	b_none->base.theme.normal.bg      = flv_style_make(15, 4, 0);
	b_none->base.theme.hover.border   = flv_border_none();
	b_none->base.theme.hover.bg       = flv_style_make(15, 8, 0);
	b_none->base.theme.focus.border = flv_border_none();
	b_none->base.theme.focus.bg     = flv_style_make(15, 1, FLV_ATTR_BOLD);
	b_none->base.theme.active.bg     = flv_style_make(15, 3, FLV_ATTR_BOLD);
	flv_button_set_size(b_none, 12, 3);
	flv_layout_add(row2, (flv_widget *)b_none);

	flv_button *b_single = flv_button_new("Single", NULL, NULL);
	b_single->base.theme.normal.border = flv_border_single();
	flv_button_set_size(b_single, 12, 3);
	flv_layout_add(row2, (flv_widget *)b_single);

	flv_button *b_double = flv_button_new("Double", NULL, NULL);
	b_double->base.theme.normal.border = flv_border_double();
	flv_button_set_size(b_double, 12, 3);
	flv_layout_add(row2, (flv_widget *)b_double);

	flv_button *b_rounded = flv_button_new("Rounded", NULL, NULL);
	b_rounded->base.theme.normal.border = flv_border_rounded();
	flv_button_set_size(b_rounded, 12, 3);
	flv_layout_add(row2, (flv_widget *)b_rounded);

	flv_form_add(form, (flv_widget *)row2);

	/* ============================================================ */
	/*  [3] Focus / hover                                           */
	/* ============================================================ */
	flv_form_add(form, (flv_widget *)make_header(
		"[3] Focus (Tab) and hover (mouse)"));

	flv_layout *row3 = make_row();

	flv_button *b_focus = flv_button_new("Tab me", NULL, NULL);
	flv_button_set_size(b_focus, 12, 3);
	flv_layout_add(row3, (flv_widget *)b_focus);

	flv_button *b_hover = flv_button_new("Hover me", NULL, NULL);
	b_hover->base.theme.hover.border = flv_border_heavy();
	b_hover->base.theme.hover.bg     = flv_style_make(0, 10, FLV_ATTR_BOLD);
	flv_button_set_size(b_hover, 12, 3);
	flv_layout_add(row3, (flv_widget *)b_hover);

	flv_form_add(form, (flv_widget *)row3);

	/* ============================================================ */
	/*  [4] Click flash                                             */
	/* ============================================================ */
	flv_form_add(form, (flv_widget *)make_header(
		"[4] Click flash — Enter or click, watch the yellow flash"));

	flv_text *flash_status = flv_text_new("(no clicks yet)");
	flash_status->base.theme.normal.bg =
	flv_style_make(3, FLV_COLOR_TRANSPARENT, 0);
	flv_form_add(form, (flv_widget *)flash_status);

	flv_button *b_flash = flv_button_new("Flash demo", on_flash_click,
										 flash_status);
	/* Override the default pressed style with a loud yellow flash. */
	b_flash->base.theme.active.bg           = flv_style_make(0, 3, FLV_ATTR_BOLD);
	b_flash->base.theme.active.border       = flv_border_double();
	b_flash->base.theme.active.border_color =
	flv_style_make(11, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);
	flv_button_set_size(b_flash, 15, 3);
	flv_form_add(form, (flv_widget *)b_flash);

	/* ============================================================ */
	/*  [5] Busy state                                              */
	/* ============================================================ */
	flv_form_add(form, (flv_widget *)make_header(
		"[5] Busy state — click Submit, wait 5s"));

	g_busy.status = flv_text_new("Ready");
	g_busy.status->base.theme.normal.bg =
	flv_style_make(3, FLV_COLOR_TRANSPARENT, 0);
	flv_form_add(form, (flv_widget *)g_busy.status);

	g_busy.btn = flv_button_new("Submit", on_busy_click, &g_busy);
	g_busy.btn->base.theme.normal.bg  = flv_style_make(15, 2, 0);
	g_busy.btn->base.theme.focus.bg = flv_style_make(15, 2, FLV_ATTR_BOLD);
	flv_button_set_size(g_busy.btn, 15, 3);
	flv_form_add(form, (flv_widget *)g_busy.btn);

	g_busy.busy_until_ms = 0;

	/* ============================================================ */
	/*  Setup                                                       */
	/* ============================================================ */
	flv_window_add_child(win, (flv_widget *)form);
	flv_widget_set_focused((flv_widget *)win, 1);

	/* ============================================================ */
	/*  Main loop                                                   */
	/* ============================================================ */
	int running = 1;
	int needs_redraw = 1;

	while (running)
	{
		flv_event ev;
		while (flv_wait_event_timeout(&ev, 16))
		{
			needs_redraw = 1;
			if (ev.type == FLV_EV_KEY)
			{
				if (ev.key == FLV_KEY_ESC) { running = 0; break; }
				flv_widget_handle_key((flv_widget *)win, ev.key);
			}
			else if (ev.type == FLV_EV_MOUSE)
			{
				flv_widget_handle_mouse((flv_widget *)win, ev.mouse_ev,
										ev.mouse_x, ev.mouse_y);
			}
		}
		if (!running) break;

		/* Advance the whole tree's flash timers in one call. */
		if (flv_widget_tick((flv_widget *)win))
			needs_redraw = 1;

		/* Simulate the async operation. */
		if (g_busy.busy_until_ms > 0 &&
			flv_now_ms() >= g_busy.busy_until_ms)
		{
			g_busy.busy_until_ms = 0;

			flv_widget_set_enabled((flv_widget *)g_busy.btn, 1);
			g_busy.btn->base.theme.disabled = g_busy.saved_disabled;

			/* Only restore focus if nothing else stole it during
			 * the busy period. If the user pressed Tab to another
			 * field while the button was disabled, we should not
			 * yank focus back. */
			if (g_busy.had_focus &&
				flv_form_get_focused(form) < 0)
			{
				flv_widget_set_focused((flv_widget *)g_busy.btn, 1);
			}
			flv_button_set_label(g_busy.btn, "Submit");
			flv_text_set_text(g_busy.status, "Async operation completed");
			needs_redraw = 1;
		}

		if (needs_redraw)
		{
			flv_canvas_fill(canvas, flv_rect_make(0, 0, w, h), ' ',
							flv_style_default());
			flv_widget_draw((flv_widget *)win, canvas);
			flv_render(canvas);
			needs_redraw = 0;
		}
	}

	/* ============================================================ */
	/*  Cleanup                                                     */
	/* ============================================================ */
	flv_widget *all[] = {
		(flv_widget *)g_busy.btn,
		(flv_widget *)g_busy.status,
		(flv_widget *)b_flash,
		(flv_widget *)flash_status,
		(flv_widget *)row3,
		(flv_widget *)b_hover,
		(flv_widget *)b_focus,
		(flv_widget *)row2,
		(flv_widget *)b_rounded,
		(flv_widget *)b_double,
		(flv_widget *)b_single,
		(flv_widget *)b_none,
		(flv_widget *)row1,
		(flv_widget *)b_tall,
		(flv_widget *)b_submit,
		(flv_widget *)b_cancel,
		(flv_widget *)b_ok,
	};
	for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++)
		flv_widget_destroy(all[i]);
	flv_widget_destroy((flv_widget *)form);
	flv_widget_destroy((flv_widget *)win);

	flv_canvas_free(canvas);
	flv_shutdown();
	return 0;
}
