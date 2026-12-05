#include <stdio.h>
#include "widget/widget.h"
#include "event/keys.h"

/*
 * widget.c - Core widget implementation file.
 *
 * This file currently only holds the global mouse capture state.
 * The rest of the widget logic is implemented as static inline
 * functions in widget.h for performance and simplicity.
 */

/*
 * Global mouse capture state.
 *
 * Defined here (and not in the header) to maintain a single instance
 * per process. ncurses is global and not thread-safe, so a static
 * variable fits the rest of the architecture.
 *
 * When a widget handles a PRESS event and returns 1, the dispatcher
 * sets this pointer. Subsequent MOVE, RELEASE, and CLICK events are
 * routed directly to this widget, bypassing the normal tree traversal.
 * This guarantees that drag gestures (like dragging a scrollbar thumb)
 * work correctly even if the pointer leaves the widget's rect.
 */
static flv_widget *g_mouse_capture = NULL;

/* Default key configuration */
flv_keybindings flv_global_keys = {
	.focus_next      = FLV_KEY_TAB,
	.focus_prev      = FLV_KEY_SHIFT_TAB,   /* 0x100A, same as 0401 */
	.focus_up        = FLV_KEY_UP,
	.focus_down      = FLV_KEY_DOWN,
	.focus_page_up   = FLV_KEY_PAGE_UP,
	.focus_page_down = FLV_KEY_PAGE_DOWN,
	.focus_first     = FLV_KEY_HOME,
	.focus_last      = FLV_KEY_END,
	.click           = FLV_KEY_ENTER,
};

/*
 * flv_widget_mouse_capture - Return the widget currently capturing
 *                            mouse events, or NULL if none.
 */
flv_widget *flv_widget_mouse_capture(void)
{
	return g_mouse_capture;
}

/*
 * flv_widget_set_mouse_capture - Set the widget that will capture
 *                                subsequent mouse events.
 *
 * Pass NULL to release the capture. The dispatcher automatically
 * clears the capture when the RELEASE or CLICK event is delivered
 * to the captured widget.
 */
void flv_widget_set_mouse_capture(flv_widget *w)
{
	g_mouse_capture = w;
}

int flv_widget_handle_mouse(flv_widget *w, flv_mouse_event ev,
							int x, int y)
{
	if (!w) return 0;

	flv_widget *cap = flv_widget_mouse_capture();
	if (cap && !cap->enabled)
	{
		flv_widget_set_mouse_capture(NULL);
		cap = NULL;
	}

	if (cap && ev != FLV_MOUSE_EVENT_PRESS)
	{
		int r = cap->vt.handle_mouse ? cap->vt.handle_mouse(cap, ev, x, y) : 0;

		if (ev == FLV_MOUSE_EVENT_CLICK && cap->on_click &&
			flv_rect_contains(cap->rect, x, y))
		{
			flv_widget_emit_click(cap);
			r = 1;
		}

		if (ev == FLV_MOUSE_EVENT_RELEASE || ev == FLV_MOUSE_EVENT_CLICK)
			flv_widget_set_mouse_capture(NULL);
		return r;
	}

	if (!w->enabled) return 0;

	int r = w->vt.handle_mouse ? w->vt.handle_mouse(w, ev, x, y) : 0;

	if (ev == FLV_MOUSE_EVENT_CLICK && w->on_click &&
		flv_rect_contains(w->rect, x, y))
	{
		flv_widget_emit_click(w);
		r = 1;
	}

	if (ev == FLV_MOUSE_EVENT_PRESS && r && !flv_widget_mouse_capture())
		flv_widget_set_mouse_capture(w);

	return r;
}

static int find_collect(flv_widget *w, flv_widget_type type,
						flv_widget ***array, int *count, int *cap)
{
	if (type == FLV_WIDGET_TYPE_ANY || w->type == type)
	{
		if (*count >= *cap)
		{
			int ncap = *cap ? *cap * 2 : 8;
			flv_widget **tmp = realloc(*array,
									   (size_t)ncap * sizeof(flv_widget *));
			if (!tmp) return -1;
			*array = tmp;
			*cap = ncap;
		}
		(*array)[(*count)++] = w;
	}
	return 0;
}

static int find_walk(flv_widget *w, flv_widget_type type, flv_find_mode mode,
					 flv_widget ***array, int *count, int *cap)
{
	flv_widget **children;
	int n = flv_widget_get_children(w, &children);
	for (int i = 0; i < n; i++)
	{
		flv_widget *c = children[i];
		if (find_collect(c, type, array, count, cap) < 0) return -1;
		if (mode == FLV_FIND_RECURSE)
		{
			if (find_walk(c, type, mode, array, count, cap) < 0) return -1;
		}
	}
	return 0;
}

int flv_widget_find_by_type(flv_widget *root, flv_widget_type type,
							flv_find_mode mode, flv_widget ***out_array)
{
	if (!root || !out_array) return -1;
	*out_array = NULL;
	int count = 0, cap = 0;
	if (find_walk(root, type, mode, out_array, &count, &cap) < 0)
	{
		free(*out_array);
		*out_array = NULL;
		return -1;
	}
	return count;
}
