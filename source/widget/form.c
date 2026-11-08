#include "widget/form.h"
#include "event/keys.h"
#include <stdlib.h>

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
	flv_widget_state *state = flv_widget_get_state((flv_widget *)f);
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

	flv_widget_state *state = flv_widget_get_state(base);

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

	/* Viewport clip rect for children. */
	flv_rect old_rect = flv_canvas_rect(c);
	flv_rect viewport = flv_rect_make(inner_x, inner_y, content_w, inner_h);
	flv_rect clip_rect = flv_rect_intersect(old_rect, viewport);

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

		child->rect = flv_rect_make(child_x, cy, child_w, child->rect.h);

		if (child->rect.y + child->rect.h > inner_y &&
			child->rect.y < inner_y + inner_h)
		{
			flv_canvas_set_rect(c, clip_rect);
			flv_widget_draw(child, c);
			flv_canvas_set_rect(c, old_rect);
		}

		cy += child->rect.h + m.bottom + f->spacing;
	}

	if (has_bar)
	{
		f->scrollbar->base.rect = flv_rect_make(inner_x + inner_w - 1, inner_y, 1, inner_h);
		flv_scrollbar_set_state(f->scrollbar, content_h, inner_h, f->scroll_top);
		flv_widget_draw((flv_widget *)f->scrollbar, c);
	}
}

static void form_focus_first(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	if (f->nchildren > 0) {
		f->focused_index = 0;
		flv_widget_set_focused(f->children[0], 1);
		ensure_visible(f);
	}
}

static void form_focus_last(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	if (f->nchildren > 0) {
		f->focused_index = f->nchildren - 1;
		flv_widget_set_focused(f->children[f->focused_index], 1);
		ensure_visible(f);
	}
}

static void form_focus_clear(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	if (f->focused_index >= 0 && f->focused_index < f->nchildren) {
		flv_widget_set_focused(f->children[f->focused_index], 0);
	}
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
		if (f->focused_index < 0)
		{
			f->focused_index = 0;
			flv_widget_set_focused(f->children[0], 1);
			ensure_visible(f);
			return 1;
		}
		if (f->focused_index >= f->nchildren - 1)
			return 0;

		flv_widget_set_focused(f->children[f->focused_index], 0);
		f->focused_index++;
		flv_widget_set_focused(f->children[f->focused_index], 1);
		ensure_visible(f);
		return 1;
	}

	if (key == flv_global_keys.focus_prev)
	{
		if (f->focused_index < 0)
		{
			f->focused_index = f->nchildren - 1;
			flv_widget_set_focused(f->children[f->focused_index], 1);
			ensure_visible(f);
			return 1;
		}
		if (f->focused_index <= 0)
			return 0;

		flv_widget_set_focused(f->children[f->focused_index], 0);
		f->focused_index--;
		flv_widget_set_focused(f->children[f->focused_index], 1);
		ensure_visible(f);
		return 1;
	}
	/* Handle scrolling if the child didn't consume the key */
	int _, r_h;
	form_get_inner(f, &_, &_, &_, &r_h);
	int content_h = total_content_height(f);
	int max_top = content_h - r_h;
	if (max_top < 0) max_top = 0;

	if (key == FLV_KEY_UP) /* Up */
	{
		if (f->scroll_top > 0)
		{
			f->scroll_top--;
			return 1;
		}
	}
	if (key == FLV_KEY_DOWN) /* Down */
	{
		if (f->scroll_top < max_top)
		{
			f->scroll_top++;
			return 1;
		}
	}
	if (key == FLV_KEY_PAGE_UP) /* Page Up */
	{
		f->scroll_top -= r_h;
		if (f->scroll_top < 0)
		{
			f->scroll_top = 0;
			return 1;
		}
	}
	if (key == FLV_KEY_PAGE_DOWN) /* Page Down */
	{
		f->scroll_top += r_h;
		if (f->scroll_top > max_top)
		{
			f->scroll_top = max_top;
			return 1;
		}
	}
	if (key == FLV_KEY_HOME) /* Home */
	{
		f->scroll_top = 0;
		return 1;
	}
	if (key == FLV_KEY_END) /* End */
	{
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

/*
 * flv_form_new - Allocate and initialize an empty form.
 */
flv_form *flv_form_new(void)
{
	flv_form *f = calloc(1, sizeof(*f));
	if (!f) return NULL;

	f->base.vt.draw         = form_draw;
	f->base.vt.handle_key   = form_handle_key;
	f->base.vt.handle_mouse = form_handle_mouse;
	f->base.vt.focus_first = form_focus_first;
	f->base.vt.focus_last  = form_focus_last;
	f->base.vt.focus_clear = form_focus_clear;
	f->base.vt.destroy      = form_destroy;

	/* Widgets are enabled by default; calloc leaves this at 0. */
	f->base.enabled = 1;

	f->child_margin  = 0;   /* default: no margin beyond children's own */
	f->spacing       = 1;
	f->stretch_width = 1;
	f->scrollbar     = flv_scrollbar_new(FLV_SCROLLBAR_VERTICAL, on_scrollbar_change, f);

	f->base.theme.normal.border  = flv_border_none();
	f->base.theme.normal.bg      = flv_style_default();
	f->base.theme.hover.border   = flv_border_none();
	f->base.theme.hover.bg       = flv_style_default();
	f->base.theme.focused.border = flv_border_none();
	f->base.theme.focused.bg     = flv_style_default();

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&f->base);

	return f;
}

/*
 * flv_form_add - Append a child widget to the form.
 *
 * The first child added receives focus automatically, and
 * `focused_index` is initialized to 0. This matches the documented
 * behavior and prevents crashes when Tab is pressed before any
 * manual focus setup.
 */
void flv_form_add(flv_form *f, flv_widget *child)
{
	if (!f || !child) return;
	if (f->nchildren >= f->cap)
	{
		f->cap = f->cap ? f->cap * 2 : 8;
		f->children = realloc(f->children, f->cap * sizeof(flv_widget *));
	}
	/* The first child receives focus automatically, as documented. */
	/*if (f->nchildren == 0)
	{
		flv_widget_set_focused(child, 1);
		f->focused_index = 0;
	}*/
	f->children[f->nchildren++] = child;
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
