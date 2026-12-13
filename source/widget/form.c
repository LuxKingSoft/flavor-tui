#include "widget/form.h"
#include "event/keys.h"
#include "widget/textbox.h"
#include "core/validity.h"
#include <stdlib.h>
#include <string.h>

/*
 * form.c - Implementation of the vertical form container with scrolling.
 *
 * The form stacks its children vertically, respecting their margins
 * and the form's `child_margin` and `spacing`. If the total height
 * of the children exceeds the form's inner height, a vertical
 * scrollbar is shown, and the form clips children to the visible
 * viewport.
 *
 * Key logic:
 *   - `total_content_height`: Computes the full height needed to draw
 *     all children, including margins and spacing.
 *   - `ensure_visible`: Adjusts `scroll_top` so the focused child is
 *     fully visible.
 *   - `form_draw`: Calculates the viewport, clips the canvas, and
 *     draws each visible child.
 *   - `form_handle_key`: Handles Tab/Shift-Tab focus cycling, forwards
 *     other keys to the focused child, and handles scroll keys.
 *   - `form_handle_mouse`: Forwards mouse events to the scrollbar and
 *     children, and handles click-to-focus.
 */

/*
 * form_get_inner - Calculate the inner content area, respecting the border.
 *
 * The inner area is the rect minus the border width (0 or 1 cell on
 * each side). This is the area where children are actually drawn.
 */
static void form_get_inner(const flv_form *f, int *x, int *y, int *w, int *h)
{
	const flv_widget_state *state = flv_widget_get_state((flv_widget *)f);
	int bw = state->border.enabled ? 1 : 0;
	*x = f->base.rect.x + bw;
	*y = f->base.rect.y + bw;
	*w = f->base.rect.w - 2 * bw;
	*h = f->base.rect.h - 2 * bw;
}

/*
 * total_content_height - Compute the total height required by all children.
 *
 * Iterates over every child, resolving its effective margin (child's
 * own margin or the form's `child_margin`), and sums:
 *   top margin + child height (default 3 if unset) + bottom margin + spacing.
 * The final spacing is subtracted because there is no gap after the
 * last child.
 */
static int total_content_height(const flv_form *f)
{
	int h = 0;
	for (int i = 0; i < f->nchildren; i++)
	{
		flv_widget *c = f->children[i];
		flv_margin m = flv_widget_effective_margin(c, f->child_margin);
		int ch = c->rect.h ? c->rect.h : 3;
		h += m.top + ch + m.bottom + f->spacing;
	}
	if (f->nchildren > 0) h -= f->spacing;
	return h;
}

/*
 * on_scrollbar_change - Update the scroll offset when the scrollbar moves.
 */
static void on_scrollbar_change(void *user, int new_offset)
{
	flv_form *f = (flv_form *)user;
	f->scroll_top = new_offset;
}

/*
 * ensure_visible - Adjust scroll_top so the focused child is visible.
 *
 * Calculates the Y position of the focused child relative to the top
 * of the content (including margins). If the child is above the
 * viewport, scrolls up. If it is below, scrolls down. The result is
 * clamped to avoid negative scroll.
 */
static void ensure_visible(flv_form *f)
{
	if (f->focused_index < 0 || f->focused_index >= f->nchildren) return;

	int _, r_h;
	form_get_inner(f, &_, &_, &_, &r_h);

	/*
	 * If the form has not been given a height yet (e.g., during
	 * initial focus propagation before the first draw), do not attempt
	 * to calculate scrolling. Otherwise, the formula will push the scroll
	 * down thinking the viewport is size 0.
	 */
	if (r_h <= 0) return;

	int content_y = 0;
	int child_h   = 0;
	for (int i = 0; i <= f->focused_index; i++)
	{
		flv_widget *c = f->children[i];
		flv_margin m = flv_widget_effective_margin(c, f->child_margin);
		int h = c->rect.h ? c->rect.h : 3;
		content_y += m.top;
		if (i < f->focused_index)
		{
			content_y += h + m.bottom + f->spacing;
		}
		else
		{
			child_h = h + m.bottom;
		}
	}

	if (content_y - f->scroll_top < 0)
	{
		f->scroll_top = content_y;
	}
	else if (content_y + child_h - f->scroll_top > r_h)
	{
		f->scroll_top = content_y + child_h - r_h;
	}
	if (f->scroll_top < 0) f->scroll_top = 0;
}

/*
 * form_draw - Render the form, its border, children, and scrollbar.
 *
 * Steps:
 *   1. Fill background and draw border.
 *   2. Calculate inner content area.
 *   3. Compute total content height and determine if a scrollbar is needed.
 *   4. Set up a viewport clip rect for children (to prevent overflow).
 *   5. Iterate over children, compute their rects (respecting margins,
 *      stretch, and alignment), and draw them if they intersect the
 *      viewport. The canvas clip rect is temporarily set to the viewport
 *      while drawing each child.
 *   6. Draw the scrollbar if needed.
 */
static void form_draw(flv_widget *base, flv_canvas *c)
{
	flv_form *f = (flv_form *)base;
	flv_rect r = f->base.rect;
	if (r.w <= 0 || r.h <= 0) return;

	const flv_widget_state *state = flv_widget_get_state(base);

	flv_canvas_fill(c, r, ' ', state->bg);

	if (state->border.enabled && r.w > 2 && r.h > 2)
	{
		flv_canvas_put(c, r.x,           r.y,           state->border.tl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y,           state->border.tr, state->border_color);
		flv_canvas_put(c, r.x,           r.y + r.h - 1, state->border.bl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, state->border.br, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y,           r.w - 2, state->border.h, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y + r.h - 1, r.w - 2, state->border.h, state->border_color);
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2, state->border.v, state->border_color);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, state->border.v, state->border_color);
	}

	int inner_x, inner_y, inner_w, inner_h;
	form_get_inner(f, &inner_x, &inner_y, &inner_w, &inner_h);
	if (inner_w <= 0 || inner_h <= 0) return;

	int content_h = total_content_height(f);
	int has_bar   = (content_h > inner_h);
	int content_w = inner_w - (has_bar ? 1 : 0);

	/*
	 * Viewport clip: per-axis intersection with the incoming clip.
	 *
	 * Form tightens BOTH axes to the viewport (the form scrolls
	 * vertically but not horizontally, so both axes are bounded by
	 * the same viewport rect), but must preserve any per-axis state
	 * the parent set. This is what makes a form inside a
	 * VISIBLE/AUTO layout behave correctly: the form's Y axis is
	 * clipped to its scrollable viewport while the X axis stays as
	 * the parent left it (VISIBLE lets content escape). Collapsing
	 * to a single rect would silently degrade the parent's VISIBLE
	 * axis to HIDDEN, breaking the intent.
	 *
	 * The intersection is computed twice (once per axis) even when
	 * old_clip.x == old_clip.y (the common case), because the cost
	 * is negligible and the code stays uniform with layout_draw and
	 * textbox_draw.
	 */
	flv_clip old_clip  = flv_canvas_get_clip(c);
	flv_rect viewport  = flv_rect_make(inner_x, inner_y, content_w, inner_h);
	flv_clip draw_clip = {
		flv_rect_intersect(old_clip.x, viewport),
		flv_rect_intersect(old_clip.y, viewport)
	};

	int cy = inner_y - f->scroll_top;

	for (int i = 0; i < f->nchildren; i++)
	{
		flv_widget *child = f->children[i];
		flv_margin m = flv_widget_effective_margin(child, f->child_margin);

		cy += m.top;

		int avail_w = content_w - m.left - m.right;
		if (avail_w < 0) avail_w = 0;
		int child_w = f->stretch_width ? avail_w :
		(child->rect.w < avail_w ? child->rect.w : avail_w);
		int child_x = inner_x + m.left;

		if (!f->stretch_width)
		{
			int extra = avail_w - child_w;
			if (child->align == FLV_ALIGN_CENTER) child_x += extra / 2;
			else if (child->align == FLV_ALIGN_RIGHT) child_x += extra;
		}
		/* Consistent with total_content_height: h == 0 defaults to 3. */
		int child_h = child->rect.h ? child->rect.h : 3;
		child->rect = flv_rect_make(child_x, cy, child_w, child_h);

		if (flv_clip_intersects_rect(draw_clip, child->rect))
		{
			flv_canvas_set_clip(c, draw_clip);
			flv_widget_draw(child, c);
			flv_canvas_set_clip(c, old_clip);
		}

		cy += child_h + m.bottom + f->spacing;
	}

	if (has_bar)
	{
		f->scrollbar->base.rect = flv_rect_make(inner_x + inner_w - 1, inner_y, 1, inner_h);
		flv_scrollbar_set_state(f->scrollbar, content_h, inner_h, f->scroll_top);
		flv_widget_draw((flv_widget *)f->scrollbar, c);
	}
}

/*
 * form_next_tab_stop - Find the next child (index) that participates
 * in Tab navigation.
 *
 *   from : current index, or -1 if none
 *   dir  : +1 forward, -1 backward
 *
 * Skips children with tab_stop == 0 or enabled == 0.
 * Returns -1 if no such child exists in the requested direction.
 * Does NOT wrap: wrap-around is handled by the caller (window, or
 * form if wrap_focus is set — Bloque 2).
 */
static int form_next_tab_stop(const flv_form *f, int from, int dir)
{
	int n = f->nchildren;
	if (n == 0) return -1;

	int start = (from < 0) ? (dir > 0 ? -1 : n) : from;

	for (int step = 1; step <= n; step++)
	{
		int i = start + dir * step;
		if (i < 0 || i >= n) return -1;
		flv_widget *c = f->children[i];
		if (c->tab_stop && c->enabled) return i;
	}
	return -1;
}

static void form_emit_focus_change(flv_form *f)
{
	if (!f || !f->on_focus_change) return;
	flv_widget *child = (f->focused_index >= 0 &&
	f->focused_index < f->nchildren)
	? f->children[f->focused_index] : NULL;
	f->on_focus_change(f, f->focused_index, child,
					   f->on_focus_change_user);
}

static void form_focus_first(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	int idx = form_next_tab_stop(f, -1, +1);
	if (idx < 0) return;
	f->focused_index = idx;
	flv_widget_set_focused(f->children[idx], 1);
	ensure_visible(f);
	form_emit_focus_change(f);
}

static void form_focus_last(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	int idx = form_next_tab_stop(f, f->nchildren, -1);
	if (idx < 0) return;
	f->focused_index = idx;
	flv_widget_set_focused(f->children[idx], 1);
	ensure_visible(f);
	form_emit_focus_change(f);
}

static void form_focus_clear(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	if (f->focused_index >= 0 && f->focused_index < f->nchildren) {
		flv_widget_set_focused(f->children[f->focused_index], 0);
	}
	f->focused_index = -1;
}

/*
 * form_handle_key - Process keyboard input.
 *
 * - Ignores keys if the form is disabled or has no children.
 * - Tab and Shift-Tab cycle focus between children (using the
 *   flv_widget_set_focused helper, which fires focus callbacks).
 * - Other keys are forwarded to the focused child first.
 * - If the child does not consume the key, the form handles scroll
 *   keys (Up, Down, Page Up, Page Down, Home, End).
 */
static int form_handle_key(flv_widget *base, int key)
{
	flv_form *f = (flv_form *)base;
	if (!base->enabled) return 0;
	if (f->nchildren == 0) return 0;

	/* Give child first crack */
	if (f->focused_index >= 0 && f->focused_index < f->nchildren)
	{
		if (flv_widget_handle_key(f->children[f->focused_index], key))
			return 1;
	}

	if (key == flv_global_keys.focus_next)
	{
		int next = form_next_tab_stop(f, f->focused_index, +1);
		if (next < 0 && f->wrap_focus)
			next = form_next_tab_stop(f, -1, +1);
		if (next < 0) return 0;   /* no wrap here; parent window wraps */

		if (f->focused_index >= 0 && f->focused_index < f->nchildren)
			flv_widget_set_focused(f->children[f->focused_index], 0);

		f->focused_index = next;
		flv_widget_set_focused(f->children[next], 1);
		ensure_visible(f);
		form_emit_focus_change(f);
		return 1;
	}

	if (key == flv_global_keys.focus_prev)
	{
		int prev = form_next_tab_stop(f, f->focused_index, -1);
		if (prev < 0 && f->wrap_focus)
			prev = form_next_tab_stop(f, f->nchildren, -1);
		if (prev < 0) return 0;

		if (f->focused_index >= 0 && f->focused_index < f->nchildren)
			flv_widget_set_focused(f->children[f->focused_index], 0);

		f->focused_index = prev;
		flv_widget_set_focused(f->children[prev], 1);
		ensure_visible(f);
		form_emit_focus_change(f);
		return 1;
	}
	/*
	 * Navigation keys: try focus movement first, fall back to scroll.
	 *
	 * The fallback to scroll is only exercised when there is no
	 * focusable child in the requested direction (e.g. a form of
	 * only labels) or when wrap_focus is off and we're at the
	 * boundary. In practice, a form with any focusable field never
	 * needs the scroll fallback: focus movement triggers
	 * ensure_visible() which auto-scrolls.
	 */
	int _, r_h;
	form_get_inner(f, &_, &_, &_, &r_h);
	int content_h = total_content_height(f);
	int max_top = content_h - r_h;
	if (max_top < 0) max_top = 0;

	/* --- Directional focus (focus_up / focus_down) --- */
	if (key == flv_global_keys.focus_up || key == flv_global_keys.focus_down)
	{
		int dir = (key == flv_global_keys.focus_down) ? +1 : -1;
		int next = form_next_tab_stop(f, f->focused_index, dir);
		if (next < 0 && f->wrap_focus)
		{
			next = form_next_tab_stop(f, (dir > 0) ? -1 : f->nchildren, dir);
		}

		if (next >= 0)
		{
			if (f->focused_index >= 0 && f->focused_index < f->nchildren)
			{
				flv_widget_set_focused(f->children[f->focused_index], 0);
			}
			f->focused_index = next;
			flv_widget_set_focused(f->children[next], 1);
			ensure_visible(f);
			form_emit_focus_change(f);
			return 1;
		}
		/* No focusable child in that direction: scroll by 1 row. */
		if (dir > 0 && f->scroll_top < max_top) { f->scroll_top++; return 1; }
		if (dir < 0 && f->scroll_top > 0)       { f->scroll_top--; return 1; }
		return 0;
	}

	/* --- Page-wise (focus_page_up / focus_page_down): scroll by viewport --- */
	if (key == flv_global_keys.focus_page_up)
	{
		f->scroll_top -= r_h;
		if (f->scroll_top < 0) f->scroll_top = 0;
		return 1;
	}
	if (key == flv_global_keys.focus_page_down)
	{
		f->scroll_top += r_h;
		if (f->scroll_top > max_top) f->scroll_top = max_top;
		return 1;
	}

	/* --- Home / End: focus first / last, or scroll to top / bottom --- */
	if (key == flv_global_keys.focus_first)
	{
		int idx = form_next_tab_stop(f, -1, +1);
		if (idx >= 0 && f->focused_index != idx)
		{
			if (f->focused_index >= 0 && f->focused_index < f->nchildren)
			{
				flv_widget_set_focused(f->children[f->focused_index], 0);
			}
			f->focused_index = idx;
			flv_widget_set_focused(f->children[idx], 1);
			ensure_visible(f);
			form_emit_focus_change(f);
		}
		f->scroll_top = 0;
		return 1;
	}
	if (key == flv_global_keys.focus_last)
	{
		int idx = form_next_tab_stop(f, f->nchildren, -1);
		if (idx >= 0 && f->focused_index != idx)
		{
			if (f->focused_index >= 0 && f->focused_index < f->nchildren)
			{
				flv_widget_set_focused(f->children[f->focused_index], 0);
			}
			f->focused_index = idx;
			flv_widget_set_focused(f->children[idx], 1);
			ensure_visible(f);
			form_emit_focus_change(f);
		}
		f->scroll_top = max_top;
		return 1;
	}

	return 0;
}

/*
 * form_handle_mouse - Process mouse input.
 *
 * - Updates the form's own hover state on MOVE.
 * - Forwards events to the scrollbar first (it may be dragging).
 * - On CLICK, checks if a child was clicked and updates focus.
 * - Finally, forwards the event to all children.
 */
static int form_handle_mouse(flv_widget *base, flv_mouse_event ev, int x, int y)
{
	flv_form *f = (flv_form *)base;
	int redraw = 0;

	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		int old = base->hovered;
		base->hovered = flv_rect_contains(base->rect, x, y);
		if (old != base->hovered) redraw = 1;
	}

	int _, r_h;
	form_get_inner(f, &_, &_, &_, &r_h);
	int content_h = total_content_height(f);

	if (content_h > r_h)
	{
		if (flv_widget_handle_mouse((flv_widget *)f->scrollbar, ev, x, y))
		{
			redraw = 1;
		}
	}

	if (ev == FLV_MOUSE_EVENT_CLICK)
	{
		for (int i = 0; i < f->nchildren; i++)
		{
			if (flv_rect_contains(f->children[i]->rect, x, y))
			{
				if (f->focused_index != i)
				{
					if (f->focused_index >= 0 && f->focused_index < f->nchildren)
					{
						flv_widget_set_focused(f->children[f->focused_index], 0);
					}
					f->focused_index = i;
					flv_widget_set_focused(f->children[i], 1);
					form_emit_focus_change(f);
				}
				break;
			}
		}
	}

	for (int i = 0; i < f->nchildren; i++)
	{
		if (flv_widget_handle_mouse(f->children[i], ev, x, y))
			redraw = 1;
	}
	return redraw;
}

/*
 * form_destroy - Free the form and its owned resources.
 *
 * Destroys the internal scrollbar, frees the children array, and
 * frees the form itself. Does not destroy the children (the caller
 * owns them).
 */
static void form_destroy(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	flv_widget_destroy((flv_widget *)f->scrollbar);
	free(f->children);
	free(f);
}

static int form_get_children(const flv_widget *self, flv_widget ***out)
{
	const flv_form *f = (const flv_form *)self;
	if (out) *out = f->children;
	return f->nchildren;
}

static int form_focus_child(flv_widget *self, flv_widget *child)
{
	flv_form *f = (flv_form *)self;
	for (int i = 0; i < f->nchildren; i++)
	{
		if (f->children[i] == child)
		{
			return flv_form_focus(f, i) == FLV_OK;
		}
	}
	return 0;
}

/*
 * flv_form_new - Allocate and initialize an empty form.
 */
flv_form *flv_form_new(void)
{
	flv_form *f = calloc(1, sizeof(*f));
	if (!f) return NULL;

	f->base.type            = FLV_WIDGET_TYPE_FORM;
	f->base.vt.draw         = form_draw;
	f->base.vt.handle_key   = form_handle_key;
	f->base.vt.handle_mouse = form_handle_mouse;
	f->base.vt.get_children = form_get_children;
	f->base.vt.focus_first  = form_focus_first;
	f->base.vt.focus_last   = form_focus_last;
	f->base.vt.focus_clear  = form_focus_clear;
	f->base.vt.focus_child  = form_focus_child;
	f->base.vt.destroy      = form_destroy;

	/* Focus */
	f->wrap_focus            = 0;
	f->on_focus_change       = NULL;
	f->on_focus_change_user  = NULL;

	/* Validation */
	f->novalidate            = 0;  /* validation is on by default */

	/* Widgets are enabled by default; calloc leaves this at 0. */
	f->base.enabled  = 1;
	f->base.tab_stop = 1;   /* containers participate in parent Tab cycles */

	f->child_margin  = 0;   /* default: no margin beyond children's own */
	f->spacing       = 1;
	f->stretch_width = 1;
	f->scrollbar     = flv_scrollbar_new(FLV_SCROLLBAR_VERTICAL, on_scrollbar_change, f);

	f->base.theme.normal.border  = flv_border_none();
	f->base.theme.normal.bg      = flv_style_default();
	f->base.theme.hover.border   = flv_border_none();
	f->base.theme.hover.bg       = flv_style_default();
	f->base.theme.focus.border = flv_border_none();
	f->base.theme.focus.bg     = flv_style_default();

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&f->base);
	f->base.theme.active = f->base.theme.normal;

	return f;
}

/*
 * flv_form_add - Append a child widget to the form.
 *
 * Does not change focus. If the form is later focused (via
 * flv_widget_set_focused or flv_form_focus), the first tab-stoppable
 * child will receive focus through form_focus_first().
 */
flv_error flv_form_add(flv_form *f, flv_widget *child)
{
	if (!f || !child) return FLV_INVALID_ARG;
	if (f->nchildren >= f->cap)
	{
		int new_cap = f->cap ? f->cap * 2 : 8;
		flv_widget **tmp = realloc(f->children,
								   (size_t)new_cap * sizeof(flv_widget *));
		if (!tmp) return FLV_NO_MEMORY;
		f->children = tmp;
		f->cap      = new_cap;
	}
	f->children[f->nchildren++] = child;
	return FLV_OK;
}

/*
 * flv_form_config - Set the default child margin and inter-child spacing.
 */
void flv_form_config(flv_form *f, int child_margin, int spacing)
{
	if (!f) return;
	f->child_margin = child_margin;
	f->spacing      = spacing;
}

/*
 * flv_form_set_child_margin - Set only the default child margin.
 */
void flv_form_set_child_margin(flv_form *f, int margin)
{
	if (!f) return;
	f->child_margin = margin;
}

/*
 * flv_form_set_stretch - Configure whether children stretch to the width.
 */
void flv_form_set_stretch(flv_form *f, int stretch_width)
{
	if (!f) return;
	f->stretch_width = stretch_width;
}

flv_error flv_form_focus(flv_form *f, int index)
{
	if (!f) return FLV_INVALID_ARG;
	if (index < -1 || index >= f->nchildren) return FLV_INVALID_ARG;
	if (index == f->focused_index)
	{
		if (index < 0) return FLV_OK;
		if (f->children[index]->focused) return FLV_OK;
		/* stale: falls to really refocus */
	}

	if (f->focused_index >= 0 && f->focused_index < f->nchildren)
		flv_widget_set_focused(f->children[f->focused_index], 0);

	f->focused_index = index;

	if (index >= 0)
	{
		flv_widget_set_focused(f->children[index], 1);
		ensure_visible(f);
	}

	form_emit_focus_change(f);
	return FLV_OK;
}

int flv_form_get_focused(const flv_form *f)
{
	if (!f) return -1;
	if (f->focused_index >= 0 && f->focused_index < f->nchildren)
	{
		if (f->children[f->focused_index]->focused)
			return f->focused_index;
	}
	/* Recompute if f->focused_index is stale */
	for (int i = 0; i < f->nchildren; i++)
	{
		if (f->children[i]->focused) return i;
	}
	return -1;
}

static flv_error form_focus_step(flv_form *f, int dir)
{
	if (!f) return FLV_INVALID_ARG;

	int next = form_next_tab_stop(f, f->focused_index, dir);
	if (next < 0 && f->wrap_focus)
		next = form_next_tab_stop(f, dir > 0 ? -1 : f->nchildren, dir);
	if (next < 0) return FLV_END;

	return flv_form_focus(f, next);
}

flv_error flv_form_focus_next(flv_form *f) { return form_focus_step(f, +1); }
flv_error flv_form_focus_prev(flv_form *f) { return form_focus_step(f, -1); }

void flv_form_set_wrap_focus(flv_form *f, int wrap)
{
	if (!f) return;
	f->wrap_focus = wrap ? 1 : 0;
}

void flv_form_set_on_focus_change(flv_form *f,
								  flv_form_focus_fn cb, void *user)
{
	if (!f) return;
	f->on_focus_change      = cb;
	f->on_focus_change_user = user;
}

flv_error flv_form_remove_child(flv_form *f, flv_widget *child)
{
	if (!f || !child) return FLV_INVALID_ARG;

	int idx = -1;
	for (int i = 0; i < f->nchildren; i++)
		if (f->children[i] == child) { idx = i; break; }

	if (idx < 0) return FLV_INVALID_ARG;

	int was_focused = (idx == f->focused_index);
	if (child->focused) flv_widget_set_focused(child, 0);

	memmove(&f->children[idx], &f->children[idx + 1],
			(size_t)(f->nchildren - idx - 1) * sizeof(flv_widget *));
	f->nchildren--;

	if (was_focused)
	{
		f->focused_index = -1;
		ensure_visible(f);
		form_emit_focus_change(f);
	}
	else if (f->focused_index > idx)
	{
		f->focused_index--;
	}
	return FLV_OK;
}

void flv_form_clear(flv_form *f)
{
	if (!f) return;
	for (int i = 0; i < f->nchildren; i++)
	{
		if (f->children[i]->focused)
			flv_widget_set_focused(f->children[i], 0);
	}
	f->nchildren     = 0;
	f->focused_index = -1;
	f->scroll_top    = 0;
	form_emit_focus_change(f);
}

void flv_form_set_novalidate(flv_form *f, int novalidate)
{
	if (!f) return;
	f->novalidate = novalidate ? 1 : 0;
}

int flv_form_check_validity(flv_form *f)
{
	if (!f || f->novalidate) return 0;

	flv_widget **textboxes;
	int n = flv_widget_find_by_type((flv_widget *)f,
									FLV_WIDGET_TYPE_TEXTBOX,
									FLV_FIND_RECURSE, &textboxes);
	if (n < 0) return 0;   /* OOM: treat as valid to avoid blocking submit */

		int invalid = 0;
	for (int i = 0; i < n; i++)
	{
		flv_textbox *tb = (flv_textbox *)textboxes[i];
		if (tb->formnovalidate) continue;
		flv_validity_result v = flv_textbox_check_validity(tb);
		if (!flv_validity_is_valid(&v)) invalid++;
	}
	free(textboxes);
	return invalid;
}

int flv_form_report_validity(flv_form *f)
{
	if (!f || f->novalidate) return 0;

	flv_widget **textboxes;
	int n = flv_widget_find_by_type((flv_widget *)f,
									FLV_WIDGET_TYPE_TEXTBOX,
									FLV_FIND_RECURSE, &textboxes);
	if (n < 0) return 0;

	int invalid = 0;
	flv_widget *first_invalid = NULL;

	for (int i = 0; i < n; i++)
	{
		flv_textbox *tb = (flv_textbox *)textboxes[i];
		if (tb->formnovalidate) continue;
		flv_validity_result v = flv_textbox_check_validity(tb);
		if (!flv_validity_is_valid(&v)) {
			invalid++;
			if (!first_invalid) first_invalid = textboxes[i];
		}
	}
	free(textboxes);

	/*
	 * Focus the first invalid field. flv_widget_focus_path walks
	 * arbitrarily deep paths, so nested textboxes (inside a layout
	 * or a sub-form) are reached correctly, not just direct children.
	 */
	if (first_invalid)
		flv_widget_focus_path((flv_widget *)f, first_invalid);

	return invalid;
}
