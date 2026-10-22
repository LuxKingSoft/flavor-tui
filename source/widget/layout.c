#include "core/error.h"
#include "widget/layout.h"
#include <stdlib.h>

static void layout_draw(flv_widget *base, flv_canvas *c)
{
	flv_layout *l = (flv_layout *)base;
	flv_rect r = l->base.rect;

	if (r.w <= 0 || r.h <= 0) return;

	/*
	 * Outer margin logic:
	 *   The layout reserves `margin` cells on every side.
	 *
	 *   +--- margin ---+
	 *   |              |
	 *   m   content    m
	 *   |              |
	 *   +--- margin ---+
	 */
	int x = r.x + l->margin;
	int y = r.y + l->margin;
	int w = r.w - (l->margin * 2);
	int h = r.h - (l->margin * 2);

	if (w < 0 || h < 0) return;

	int n = l->nchildren;
	if (n == 0) return;

	/*
	 * Even split math:
	 *
	 *   total_spacing = gap * (children - 1)
	 *   available_h   = h - total_spacing
	 *   child_h       = available_h / n
	 *
	 * Example: h=20, n=3, spacing=1
	 *   total_spacing = 1 * 2 = 2
	 *   available_h   = 20 - 2 = 18
	 *   child_h       = 18 / 3 = 6
	 *
	 *   +--------+ (6)
	 *   | gap    | (1)
	 *   +--------+ (6)
	 *   | gap    | (1)
	 *   +--------+ (6)
	 *   Total: 6+1+6+1+6 = 20. Correct.
	 *
	 * Integer division means we might lose a few cells on odd
	 * numbers. For a layout this is acceptable; distributing the
	 * remainder would add complexity without visual benefit.
	 */
	if (l->dir == FLV_LAYOUT_VERTICAL) {
		int total_spacing = l->spacing * (n - 1);
		int child_h = (h - total_spacing) / n;

		for (int i = 0; i < n; i++) {
			l->children[i]->rect = flv_rect_make(x, y, w, child_h);
			flv_widget_draw(l->children[i], c);
			y += child_h + l->spacing;
		}
	} else {
		int total_spacing = l->spacing * (n - 1);
		int child_w = (w - total_spacing) / n;

		for (int i = 0; i < n; i++) {
			l->children[i]->rect = flv_rect_make(x, y, child_w, h);
			flv_widget_draw(l->children[i], c);
			x += child_w + l->spacing;
		}
	}
}

static int layout_handle_key(flv_widget *base, int key)
{
	flv_layout *l = (flv_layout *)base;
	if (l->nchildren == 0) return 0;

	/*
	 * Tab is a structural key: the layout owns it and uses it to
	 * cycle focus between children. It is never forwarded to the
	 * child, because the child would not know what to do with it.
	 */
	if (key == '\t') {
		if (l->focused_index >= 0 && l->focused_index < l->nchildren)
			l->children[l->focused_index]->focused = 0;
		l->focused_index = (l->focused_index + 1) % l->nchildren;
		l->children[l->focused_index]->focused = 1;
		return 1;
	}

	/*
	 * All other keys go to the focused child. If the child does not
	 * consume them, they bubble up to the layout's parent.
	 */
	if (l->focused_index >= 0 && l->focused_index < l->nchildren)
		return flv_widget_handle_key(l->children[l->focused_index], key);
	return 0;
}

static int layout_handle_mouse(flv_widget *base, flv_mouse_event ev,
							   int x, int y)
{
	flv_layout *l = (flv_layout *)base;

	/*
	 * Click-to-focus logic:
	 *   If the user clicks a child, give it focus. This is what
	 *   makes clicking a list inside a layout behave as expected:
	 *   subsequent arrow keys go to that list.
	 */
	if (ev == FLV_MOUSE_EVENT_CLICK) {
		for (int i = 0; i < l->nchildren; i++) {
			if (flv_rect_contains(l->children[i]->rect, x, y)) {
				if (l->focused_index != i) {
					if (l->focused_index >= 0 &&
						l->focused_index < l->nchildren)
						l->children[l->focused_index]->focused = 0;
					l->focused_index = i;
					l->children[i]->focused = 1;
				}
				break;
			}
		}
	}

	for (int i = 0; i < l->nchildren; i++) {
		if (flv_widget_handle_mouse(l->children[i], ev, x, y))
			return 1;
	}
	return 0;
}

static void layout_destroy(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	free(l->children);
	free(l);
}

flv_layout *flv_layout_new(flv_layout_dir dir)
{
	flv_layout *l = calloc(1, sizeof(*l));
	if (!l) return NULL;

	l->base.vt.draw         = layout_draw;
	l->base.vt.handle_key   = layout_handle_key;
	l->base.vt.handle_mouse = layout_handle_mouse;
	l->base.vt.destroy      = layout_destroy;

	l->dir     = dir;
	l->margin  = 0;
	l->spacing = 0;
	return l;
}

flv_error flv_layout_add(flv_layout *l, flv_widget *child)
{
	if (!l || !child) return FLV_INVALID_ARG;

	if (l->nchildren >= l->cap) {
		int new_cap = l->cap ? l->cap * 2 : 8;
		flv_widget **tmp = realloc(l->children,
								   new_cap * sizeof(flv_widget *));
		if (!tmp) return FLV_NO_MEMORY;
		l->children = tmp;
		l->cap      = new_cap;
	}
	l->children[l->nchildren++] = child;
	return FLV_OK;
}

void flv_layout_config(flv_layout *l, int margin, int spacing)
{
	if (!l) return;
	l->margin  = margin;
	l->spacing = spacing;
}
