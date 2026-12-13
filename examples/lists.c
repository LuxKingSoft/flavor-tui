#include "core/flv.h"
#include "widget/window.h"
#include "widget/layout.h"
#include "widget/list.h"
#include "event/keys.h"

#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static void on_activate(flv_list *l, int idx, void *user)
{
	flv_window *win = (flv_window *)user;
	if (idx >= 0 && idx < l->count)
	{
		const char *text = l->items[idx];
		char title[128];
		snprintf(title, sizeof(title), "Selected: %s", text);
		flv_window_set_border(win, flv_border_block(), flv_style_make(6, FLV_COLOR_DEFAULT, 0), title);
	}
}

typedef struct { flv_window *win; const char *name; } list_focus_ctx;

static void list_on_focus_in(flv_widget *self, void *user)
{
	(void)self;
	list_focus_ctx *ctx = (list_focus_ctx *)user;
	char title[128];
	snprintf(title, sizeof(title), "Focus: %s", ctx->name);
	flv_window_set_border(ctx->win, flv_border_block(), flv_style_make(6, FLV_COLOR_DEFAULT, 0), title);
}

static void list_on_focus_out(flv_widget *self, void *user)
{
	(void)self;
	list_focus_ctx *ctx = (list_focus_ctx *)user;
	flv_window_set_border(ctx->win, flv_border_block(), flv_style_make(6, FLV_COLOR_DEFAULT, 0), "Focus: (none)");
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
	flv_window_set_screen_rect(win, flv_rect_make(0, 0, w, h));
	flv_window_set_hide_top_line(win, 1);
	flv_window_set_border(win, flv_border_block(), flv_style_make(6, FLV_COLOR_DEFAULT, 0), "Music Library (F2 toggles List 2)");

	flv_style bar = flv_style_make(15, 4, FLV_ATTR_NONE);
	flv_window_set_title_bar_style(win, bar);
	win->title_style = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT, FLV_ATTR_BOLD);

	flv_style close_n = flv_style_make(15, 1, FLV_ATTR_BOLD);
	flv_style close_h = flv_style_make(15, 9, FLV_ATTR_BOLD);
	flv_window_set_button_style(win, FLV_WINDOW_BTN_CLOSE, close_n, close_h);

	flv_layout *layout = flv_layout_new(FLV_LAYOUT_HORIZONTAL);
	flv_layout_config(layout, 1, 0);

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

	flv_list_set_on_item_click(list1, on_activate, win);
	flv_list_set_on_item_click(list2, on_activate, win);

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

	flv_layout_add(layout, (flv_widget *)list1);
	flv_layout_add(layout, (flv_widget *)list2);
	flv_window_add_child(win, (flv_widget *)layout);

	flv_widget_set_focused((flv_widget *)win, 1);

	int list2_disabled = 0;
	int running = 1;
	while (running)
	{
		flv_canvas_fill(canvas, flv_rect_make(0, 0, w, h), ' ', flv_style_default());
		flv_widget_draw((flv_widget *)win, canvas);
		flv_render(canvas);

		flv_event ev;
		flv_wait_event(&ev);

		if (ev.type == FLV_EV_KEY)
		{
			int ch = ev.key;
			if (ch == 'q' || ch == 27) { running = 0; continue; }
			if (ch == FLV_KEY_F(2))
			{
				list2_disabled = !list2_disabled;
				flv_widget_set_enabled((flv_widget *)list2, list2_disabled ? 0 : 1);
				char title[128];
				snprintf(title, sizeof(title), "List 2 %s (F2)", list2_disabled ? "disabled" : "enabled");
				flv_window_set_border(win, flv_border_block(), flv_style_make(6, FLV_COLOR_DEFAULT, 0), title);
				continue;
			}

			if (!flv_widget_handle_key((flv_widget *)win, ch))
			{
				if (ch == 'm') flv_window_activate_button(win, FLV_WINDOW_BTN_MAXIMIZE);
				if (ch == 'x') { flv_window_activate_button(win, FLV_WINDOW_BTN_CLOSE); if (flv_window_is_closed(win)) running = 0; }
			}
		}
		else if (ev.type == FLV_EV_MOUSE)
		{
			flv_widget_handle_mouse((flv_widget *)win, ev.mouse_ev, ev.mouse_x, ev.mouse_y);
		}

		flv_window_set_screen_rect(win, flv_rect_make(0, 0, w, h));
	}

	flv_widget_destroy((flv_widget *)win);
	flv_widget_destroy((flv_widget *)list1);
	flv_widget_destroy((flv_widget *)list2);
	flv_widget_destroy((flv_widget *)layout);

	flv_canvas_free(canvas);
	flv_shutdown();
	return 0;
}
