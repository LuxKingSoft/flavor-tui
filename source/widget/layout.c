#include "core/error.h"
#include "widget/layout.h"
#include <stdlib.h>

/*
 * layout.c - Implementation of the vertical/horizontal layout container.
 *
 * A layout divides its available space evenly among its children,
 * respecting per-child margins, spacing, and alignment. It does not
 * scroll; if children do not fit, they are clipped to the layout's
 * rect (or the child's slot) to prevent visual overflow.
 *
 * Key logic:
 *   - Divides the layout rect into equal-sized cells (plus spacing).
 *   - Applies the child's effective margin (child's margin or the
 *     layout's default child_margin) to determine the slot.
 *   - If `stretch_width` is true, the child fills the slot; otherwise,
 *     the child uses its own dimensions and `align` positions it.
 *   - Clips the canvas to the child's slot before drawing, ensuring
 *     no widget draws outside its assigned area.
 */

/*
 * layout_draw - Render the layout and its children.
 *
 * Calculates the available space, iterates over children, sets their
 * rects based on the layout direction, margins, and alignment, and
 * draws them with a clipped canvas rect.
 */
static void layout_draw(flv_widget *base, flv_canvas *c)
{
	flv_layout *l = (flv_layout *)base;
	flv_rect r = l->base.rect;

	if (r.w <= 0 || r.h <= 0) return;

	int n = l->nchildren;
	if (n == 0) return;

	flv_rect old_rect = flv_canvas_rect(c);

	if (l->dir == FLV_LAYOUT_VERTICAL)
	{
		int total_spacing = l->spacing * (n - 1);
		int cell_h = (r.h - total_spacing) / n;
		if (cell_h < 1) cell_h = 1;

		int cy = r.y;
		for (int i = 0; i < n; i++)
		{
			flv_widget *child = l->children[i];
			flv_margin m = flv_widget_effective_margin(child, l->child_margin);

			int avail_w = r.w - m.left - m.right;
			if (avail_w < 0) avail_w = 0;

			int child_w = l->stretch_width ? avail_w :
			(child->rect.w < avail_w ? child->rect.w : avail_w);
			int child_x = r.x + m.left;

			if (!l->stretch_width)
			{
				int extra = avail_w - child_w;
				if (child->align == FLV_ALIGN_CENTER) child_x += extra / 2;
				else if (child->align == FLV_ALIGN_RIGHT) child_x += extra;
			}

			int inner_h = cell_h - m.top - m.bottom;
			if (inner_h < 1) inner_h = 1;
			int inner_y = cy + m.top;

			child->rect = flv_rect_make(child_x, inner_y, child_w, inner_h);

			flv_rect clip_rect = flv_rect_intersect(old_rect, child->rect);
			flv_canvas_set_rect(c, clip_rect);
			flv_widget_draw(child, c);
			flv_canvas_set_rect(c, old_rect);

			cy += cell_h + l->spacing;
		}
	}
	else
	{
		int total_spacing = l->spacing * (n - 1);
		int cell_w = (r.w - total_spacing) / n;
		if (cell_w < 1) cell_w = 1;

		int cx = r.x;
		for (int i = 0; i < n; i++)
		{
			flv_widget *child = l->children[i];
			flv_margin m = flv_widget_effective_margin(child, l->child_margin);

			int avail_h = r.h - m.top - m.bottom;
			if (avail_h < 0) avail_h = 0;

			int child_h = l->stretch_width ? avail_h :
			(child->rect.h < avail_h ? child->rect.h : avail_h);
			int child_y = r.y + m.top;

			if (!l->stretch_width)
			{
				int extra = avail_h - child_h;
				if (child->align == FLV_ALIGN_CENTER) child_y += extra / 2;
				else if (child->align == FLV_ALIGN_RIGHT) child_y += extra;
			}

			int inner_w = cell_w - m.left - m.right;
			if (inner_w < 1) inner_w = 1;
			int inner_x = cx + m.left;

			child->rect = flv_rect_make(inner_x, child_y, inner_w, child_h);

			flv_rect clip_rect = flv_rect_intersect(old_rect, child->rect);
			flv_canvas_set_rect(c, clip_rect);
			flv_widget_draw(child, c);
			flv_canvas_set_rect(c, old_rect);

			cx += cell_w + l->spacing;
		}
	}
}

/*
 * layout_next_tab_stop - Next child that participates in Tab navigation.
 *
 * Same contract as form_next_tab_stop: skip children with tab_stop=0
 * or enabled=0, return -1 at the boundary (no wrap, the parent
 * container handles wrap-around).
 */
static int layout_next_tab_stop(const flv_layout *l, int from, int dir)
{
	int n = l->nchildren;
	if (n == 0) return -1;
	int start = (from < 0) ? (dir > 0 ? -1 : n) : from;
	for (int step = 1; step <= n; step++)
	{
		int i = start + dir * step;
		if (i < 0 || i >= n) return -1;
		flv_widget *c = l->children[i];
		if (c->tab_stop && c->enabled) return i;
	}
	return -1;
}

static void layout_focus_first(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	int idx = layout_next_tab_stop(l, -1, +1);
	if (idx < 0) return;
	l->focused_index = idx;
	flv_widget_set_focused(l->children[idx], 1);
}

static void layout_focus_last(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	int idx = layout_next_tab_stop(l, l->nchildren, -1);
	if (idx < 0) return;
	l->focused_index = idx;
	flv_widget_set_focused(l->children[idx], 1);
}

static void layout_focus_clear(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	if (l->focused_index >= 0 && l->focused_index < l->nchildren) {
		flv_widget_set_focused(l->children[l->focused_index], 0);
	}
}

/*
 * layout_focus_child - Focus a specific direct child of the layout.
 *
 * This is the focus_child vtable hook: it is what
 * flv_widget_focus_path() calls when it needs to route focus through
 * a layout on its way to a deeper descendant.
 *
 * Delegates to flv_widget_focus_direct_child(), which handles the
 * full bookkeeping (find the child, un-focus the previous one,
 * update focused_index, fire the focus callbacks).
 *
 * The layout does NOT scroll: unlike form, it has no ensure_visible()
 * step. If a layout overflows its rect, children are clipped by
 * layout_draw; there is no scroll offset to adjust. The caller that
 * needs scrolling should use a form instead.
 */
static int layout_focus_child(flv_widget *self, flv_widget *child)
{
	flv_layout *l = (flv_layout *)self;
	return flv_widget_focus_direct_child(l->children, l->nchildren,
										 &l->focused_index, child);
}

/*
 * layout_handle_key - Process keyboard input.
 *
 * - Ignores keys if the layout is disabled or empty.
 * - Tab and Shift-Tab cycle focus between children.
 * - Other keys are forwarded to the focused child.
 */
static int layout_handle_key(flv_widget *base, int key)
{
	flv_layout *l = (flv_layout *)base;
	if (!base->enabled) return 0;
	if (l->nchildren == 0) return 0;

	/* Give focused child first crack */
	if (l->focused_index >= 0 && l->focused_index < l->nchildren)
	{
		if (flv_widget_handle_key(l->children[l->focused_index], key))
			return 1;
	}

	if (key == flv_global_keys.focus_next)
	{
		int next = layout_next_tab_stop(l, l->focused_index, +1);
		if (next < 0) return 0;

		if (l->focused_index >= 0 && l->focused_index < l->nchildren)
			flv_widget_set_focused(l->children[l->focused_index], 0);
		l->focused_index = next;
		flv_widget_set_focused(l->children[next], 1);
		return 1;
	}

	if (key == flv_global_keys.focus_prev)
	{
		int prev = layout_next_tab_stop(l, l->focused_index, -1);
		if (prev < 0) return 0;

		if (l->focused_index >= 0 && l->focused_index < l->nchildren)
			flv_widget_set_focused(l->children[l->focused_index], 0);
		l->focused_index = prev;
		flv_widget_set_focused(l->children[prev], 1);
		return 1;
	}
	return 0;
}

/*
 * layout_handle_mouse - Process mouse input.
 *
 * - Ignores events if the layout is disabled.
 * - On CLICK, gives focus to the child under the pointer.
 * - Forwards all events to children.
 */
static int layout_handle_mouse(flv_widget *base, flv_mouse_event ev,
							   int x, int y)
{
	flv_layout *l = (flv_layout *)base;

	if (!base->enabled) return 0;

	if (ev == FLV_MOUSE_EVENT_CLICK)
	{
		for (int i = 0; i < l->nchildren; i++)
		{
			if (flv_rect_contains(l->children[i]->rect, x, y))
			{
				if (l->focused_index != i)
				{
					if (l->focused_index >= 0 &&
						l->focused_index < l->nchildren)
						flv_widget_set_focused(l->children[l->focused_index], 0);

					l->focused_index = i;
					flv_widget_set_focused(l->children[i], 1);
				}
				break;
			}
		}
	}

	for (int i = 0; i < l->nchildren; i++)
	{
		if (flv_widget_handle_mouse(l->children[i], ev, x, y))
			return 1;
	}
	return 0;
}

/*
 * layout_destroy - Free the layout and its internal array.
 * Does not destroy the children (the caller owns them).
 */
static void layout_destroy(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	free(l->children);
	free(l);
}

static int layout_get_children(const flv_widget *self, flv_widget ***out)
{
	const flv_layout *l = (const flv_layout *)self;
	if (out) *out = l->children;
	return l->nchildren;
}

/*
 * flv_layout_new - Allocate and initialize a new layout.
 */
flv_layout *flv_layout_new(flv_layout_dir dir)
{
	flv_layout *l = calloc(1, sizeof(*l));
	if (!l) return NULL;

	l->base.type            = FLV_WIDGET_TYPE_LAYOUT;
	l->base.vt.draw         = layout_draw;
	l->base.vt.handle_key   = layout_handle_key;
	l->base.vt.handle_mouse = layout_handle_mouse;
	l->base.vt.get_children = layout_get_children;
	l->base.vt.focus_first  = layout_focus_first;
	l->base.vt.focus_last   = layout_focus_last;
	l->base.vt.focus_clear  = layout_focus_clear;
	l->base.vt.focus_child  = layout_focus_child;
	l->base.vt.destroy      = layout_destroy;

	/* Widgets are enabled by default; calloc leaves this at 0. */
	l->base.enabled = 1;
	l->base.tab_stop = 1;    // containers participate to

	l->dir           = dir;
	l->child_margin  = 0;
	l->spacing       = 0;
	l->stretch_width = 1;

	/* Default theme: transparent, no border */
	l->base.theme.normal.border  = flv_border_none();
	l->base.theme.normal.bg      = flv_style_default();
	l->base.theme.hover.border   = flv_border_none();
	l->base.theme.hover.bg       = flv_style_default();
	l->base.theme.focus.border = flv_border_none();
	l->base.theme.focus.bg     = flv_style_default();

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&l->base);
	l->base.theme.active = l->base.theme.normal;

	return l;
}

/*
 * flv_layout_add - Append a child widget to the layout.
 *
 * The first child added receives focus automatically.
 */
flv_error flv_layout_add(flv_layout *l, flv_widget *child)
{
	if (!l || !child) return FLV_INVALID_ARG;

	if (l->nchildren >= l->cap)
	{
		int new_cap = l->cap ? l->cap * 2 : 8;
		flv_widget **tmp = realloc(l->children,
								   new_cap * sizeof(flv_widget *));
		if (!tmp) return FLV_NO_MEMORY;
		l->children = tmp;
		l->cap      = new_cap;
	}

	/* The first child receives focus automatically, as documented. */
	/*if (l->nchildren == 0)
	{
		flv_widget_set_focused(child, 1);
		l->focused_index = 0;
	}*/

	l->children[l->nchildren++] = child;
	return FLV_OK;
}

/*
 * flv_layout_config - Set the default child margin and spacing.
 */
void flv_layout_config(flv_layout *l, int child_margin, int spacing)
{
	if (!l) return;
	l->child_margin = child_margin;
	l->spacing      = spacing;
}

/*
 * flv_layout_set_child_margin - Set only the default child margin.
 */
void flv_layout_set_child_margin(flv_layout *l, int margin)
{
	if (!l) return;
	l->child_margin = margin;
}

/*
 * flv_layout_set_stretch - Configure whether children stretch to fill the slot.
 */
void flv_layout_set_stretch(flv_layout *l, int stretch_width)
{
	if (!l) return;
	l->stretch_width = stretch_width;
}
