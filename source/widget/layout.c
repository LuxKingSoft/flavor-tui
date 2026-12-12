#include "core/error.h"
#include "widget/layout.h"
#include <stdlib.h>

/*
 * layout.c - Implementation of the vertical/horizontal layout container.
 *
 * A layout stacks (VERTICAL) or flows (HORIZONTAL) its children, applying per-child
 * margins, spacing and alignment. It supports CSS-like per-axis overflow (overflow_x,
 * overflow_y) with optional scrollbars (AUTO/SCROLL); the default (HIDDEN) reproduces the
 * historical "equal cells, clipped" behavior.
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

/* ------------------------------------------------------------------ */
/*  Sizing helpers                                                     */
/* ------------------------------------------------------------------ */

/*
 * mode_scrolls - True if the overflow mode allows scrolling.
 *
 * AUTO and SCROLL both mean "this axis is scrollable and has a
 * scrollbar" (AUTO reserves it only when the content exceeds, SCROLL
 * reserves it always). VISIBLE and HIDDEN mean "this axis does not
 * scroll". The distinction between VISIBLE and HIDDEN is about
 * clipping, not about scrolling.
 *
 * This is the single source of truth for the `== AUTO || == SCROLL`
 * predicate. Every other function goes through mode_scrolls() or
 * layout_overflow_scrolls() so that adding a new scrollable mode
 * (e.g. FLV_OVERFLOW_HIDDEN_SCROLLABLE) requires touching this
 * function only, not every call site.
 */
static int mode_scrolls(flv_overflow m)
{
	return m == FLV_OVERFLOW_AUTO || m == FLV_OVERFLOW_SCROLL;
}

/*
 * layout_overflow_scrolls - True if the overflow mode on axis `is_y`
 * is AUTO or SCROLL (i.e. the axis can scroll and has a scrollbar).
 */
static int layout_overflow_scrolls(const flv_layout *l, int is_y)
{
	return mode_scrolls(is_y ? l->overflow_y : l->overflow_x);
}

/*
 * layout_content_extent - Compute the content extent along both axes.
 *
 * "Content extent" is the size the children would naturally occupy
 * if the layout did not constrain them. It differs from the layout
 * rect whenever an axis is content-sized (i.e. overflow_x/y is
 * AUTO/SCROLL on that axis, or stretch_width=0 on the cross axis).
 *
 * Rules:
 *
 *   Main axis (Y for VERTICAL, X for HORIZONTAL):
 *     - equal cells (default): content == rect, always fits.
 *     - content-sized (overflow_main == AUTO/SCROLL): content is the sum of
 *       (margin.top/margin.left) + child_(h/w) + margin.bottom/margin.right + spacing)
 *       over all children. main axis default to 3 when the child reports rect.h == 0.
 *
 *   Cross axis (X for VERTICAL, Y for HORIZONTAL):
 *     - stretch_width == 1: content == rect, children fill, no overflow.
 *     - stretch_width == 0: content is the max over children of
 *       (margin.left + child_w + margin.right), with child_w from
 *       the child's rect.w.
 *
 * The result is written to *out_w and *out_h. The caller compares
 * these to the rect (minus scrollbar reservations) to decide
 * scrollbar visibility.
 *
 * NOTE: cells are computed here for the *equal-cells* case so the
 * caller does not need to recompute them. For content-sized main
 * axes, cell size is not meaningful; the caller uses the child's
 * intrinsic size directly.
 */
static void layout_content_extent(const flv_layout *l, int *out_w, int *out_h,
								  int *out_main_cell)
{
	flv_rect r = l->base.rect;
	int n = l->nchildren;
	int main_is_y = (l->dir == FLV_LAYOUT_VERTICAL);

	/* NULL-tolerant: callers that do not need the cell size pass NULL. */
	int no_out_main_cell = 0;
	if (!out_main_cell) out_main_cell = &no_out_main_cell;

	if (main_is_y)
	{
		int overflow_main  = layout_overflow_scrolls(l, /*is_y=*/1);
		int overflow_cross = layout_overflow_scrolls(l, /*is_y=*/0);

		int content_h = 0;
		int content_w = 0;

		if (!overflow_main)
		{
			/* Equal cells: main axis fits exactly. */
			int total_spacing = l->spacing * (n > 1 ? n - 1 : 0);
			int cell_h = (n > 0) ? (r.h - total_spacing) / n : 0;
			if (cell_h < 1 && n > 0) cell_h = 1;
			*out_main_cell = cell_h;
			content_h = r.h;
		}
		else
		{
			/* Content-sized main: sum the children's heights. */
			*out_main_cell = 0;
			for (int i = 0; i < n; i++)
			{
				flv_widget *c = l->children[i];
				flv_margin m = flv_widget_effective_margin(c, l->child_margin);
				int ch = c->rect.h ? c->rect.h : 3;
				content_h += m.top + ch + m.bottom + l->spacing;
			}
			if (n > 0) content_h -= l->spacing;
		}

		if (!overflow_cross && l->stretch_width)
		{
			content_w = r.w;  /* children fill, no cross overflow possible */
		}
		else
		{
			/* Content-sized cross: max child width + margins. */
			content_w = 0;
			for (int i = 0; i < n; i++)
			{
				flv_widget *c = l->children[i];
				flv_margin m = flv_widget_effective_margin(c, l->child_margin);

				/*
				 * Widget without intrinsic cross size: assume it occupies the available
				 * cross extent (layout rect minus its own margins). This matches
				 * layout_draw's fallback for the same case, so content_extent and
				 * the actual drawn size agree. Without this, a layout with one zero-sized
				 * child would report content_w = 0 and rely on the global `if (content_w
				 * == 0) content_w = r.w;` fallback below, which happens to give the same
				 * result for the common case but diverges when other children have real
				 * sizes.
				 */
				int cw = c->rect.w;
				if (cw < 1) cw = r.w - m.left - m.right;
				if (cw < 0) cw = 0;

				int right = m.left + cw + m.right;
				if (right > content_w) content_w = right;
			}
			if (content_w == 0) content_w = r.w;
		}

		*out_w = content_w;
		*out_h = content_h;
	}
	else  /* HORIZONTAL */
	{
		int overflow_main  = layout_overflow_scrolls(l, /*is_y=*/0);
		int overflow_cross = layout_overflow_scrolls(l, /*is_y=*/1);

		int content_w = 0;
		int content_h = 0;

		if (!overflow_main)
		{
			int total_spacing = l->spacing * (n > 1 ? n - 1 : 0);
			int cell_w = (n > 0) ? (r.w - total_spacing) / n : 0;
			if (cell_w < 1 && n > 0) cell_w = 1;
			*out_main_cell = cell_w;
			content_w = r.w;
		}
		else
		{
			*out_main_cell = 0;
			for (int i = 0; i < n; i++)
			{
				flv_widget *c = l->children[i];
				flv_margin m = flv_widget_effective_margin(c, l->child_margin);
				int cw = c->rect.w ? c->rect.w : 3;
				content_w += m.left + cw + m.right + l->spacing;
			}
			if (n > 0) content_w -= l->spacing;
		}

		if (!overflow_cross && l->stretch_width)
		{
			content_h = r.h;
		}
		else
		{
			content_h = 0;
			for (int i = 0; i < n; i++)
			{
				flv_widget *c = l->children[i];
				flv_margin m = flv_widget_effective_margin(c, l->child_margin);

				/* Widget without intrinsic cross size: same fallback as the
				 * VERTICAL cross branch. See the longer comment there. */
				int ch = c->rect.h;
				if (ch < 1) ch = r.h - m.top - m.bottom;
				if (ch < 0) ch = 0;

				int bottom = m.top + ch + m.bottom;
				if (bottom > content_h) content_h = bottom;
			}
			if (content_h == 0) content_h = r.h;
		}

		*out_w = content_w;
		*out_h = content_h;
	}
}

/*
 * layout_resolve_scrollbars - Decide which scrollbars are present.
 *
 * Two-pass resolution (browsers do the same):
 *   1. Compute has_vbar / has_hbar assuming no scrollbar reserved.
 *   2. Recompute with the other axis's scrollbar occupying one cell.
 *      A scrollbar on one axis can push the other axis over its
 *      threshold (content that barely fit becomes overflow because
 *      the viewport shrank by 1).
 *
 * SCROLL always reserves its axis; AUTO reserves only when needed.
 * VISIBLE/HIDDEN never reserve (they do not have a scrollbar).
 *
 * Returns nothing; the caller reads the two output flags and the
 * viewport size (rect minus reserved scrollbar cells).
 */
static void layout_resolve_scrollbars(const flv_layout *l, int content_w, int content_h,
									  int *has_hbar, int *has_vbar, int *vp_w, int *vp_h)
{
	/* NULL-tolerant: callers that only need the viewport size pass NULL
	 * for has_hbar / has_vbar. The two flags are needed internally for the
	 * two-pass resolution, so we use scratch variables. */
	int scratch_h = 0, scratch_v = 0;
	if (!has_hbar) has_hbar = &scratch_h;
	if (!has_vbar) has_vbar = &scratch_v;

	flv_rect r = l->base.rect;

	int want_h = layout_overflow_scrolls(l, /*is_y=*/0);
	int want_v = layout_overflow_scrolls(l, /*is_y=*/1);

	/* Pass 1: no reservation. */
	*has_hbar = want_h && (l->overflow_x == FLV_OVERFLOW_SCROLL || content_w > r.w);
	*has_vbar = want_v && (l->overflow_y == FLV_OVERFLOW_SCROLL || content_h > r.h);

	/* Pass 2: account for the other axis's bar. */
	int w = r.w - (*has_vbar ? 1 : 0);
	int h = r.h - (*has_hbar ? 1 : 0);
	if (want_h && (*has_hbar == 0) && content_w > w) *has_hbar = 1;
	if (want_v && (*has_vbar == 0) && content_h > h) *has_vbar = 1;

	*vp_w = r.w - (*has_vbar ? 1 : 0);
	*vp_h = r.h - (*has_hbar ? 1 : 0);
}

/*
 * layout_clamp_scroll - Clamp scroll_x / scroll_y to the valid range.
 *
 * Called from operations that may shrink the content (remove_child)
 * so the next draw does not show an empty strip past the content.
 * layout_draw() clamps on every frame anyway, but doing it here
 * prevents a one-frame glitch if the app renders between the
 * structural change and the next natural redraw.
 *
 * No-op before the first draw (rect == 0): there is nothing to clamp
 * against yet, and the first draw will do it anyway.
 */
static void layout_clamp_scroll(flv_layout *l)
{
	flv_rect r = l->base.rect;
	if (r.w <= 0 || r.h <= 0) return;

	int content_w, content_h;
	layout_content_extent(l, &content_w, &content_h, NULL);

	int vp_w, vp_h;
	layout_resolve_scrollbars(l, content_w, content_h, NULL, NULL, &vp_w, &vp_h);

	int max_scroll_x = content_w - vp_w;
	int max_scroll_y = content_h - vp_h;
	if (max_scroll_x < 0) max_scroll_x = 0;
	if (max_scroll_y < 0) max_scroll_y = 0;

	if (l->scroll_x < 0) l->scroll_x = 0;
	if (l->scroll_y < 0) l->scroll_y = 0;
	if (l->scroll_x > max_scroll_x) l->scroll_x = max_scroll_x;
	if (l->scroll_y > max_scroll_y) l->scroll_y = max_scroll_y;
}

/*
 * layout_clip_for - Compute the effective canvas clip rect.
 *
 *   VISIBLE : no additional clip (return the current canvas rect).
 *   HIDDEN  : clip to the layout's rect (CSS "hidden").
 *   AUTO    : clip to the viewport (rect minus scrollbar reservations).
 *   SCROLL  : same as AUTO.
 *
 * The caller intersects this with the current canvas rect before
 * drawing each child.
 *
 * LIMITATION - per-axis clipping is not possible today:
 *   flv_canvas exposes a single clip rect, not separate X / Y clips.
 *   When one axis is AUTO/SCROLL and the other is VISIBLE, the
 *   VISIBLE axis is clipped too, because the viewport rect (which
 *   subtracts scrollbar cells on the AUTO axis) becomes the single
 *   clip source. Truly per-axis clipping would require drawing the
 *   children twice with different clips, doubling the draw cost for
 *   a rare configuration. The common combinations
 *   (VISIBLE / VISIBLE, HIDDEN / HIDDEN, AUTO / HIDDEN, HIDDEN / AUTO,
 *   AUTO / AUTO, SCROLL / *) all behave correctly.
 */
static flv_rect layout_clip_for(const flv_layout *l, flv_rect cur_clip, int vp_w, int vp_h)
{
	flv_rect r = l->base.rect;

	/* layout_overflow_visible could also be used here */
	if (l->overflow_x == FLV_OVERFLOW_VISIBLE &&
		l->overflow_y == FLV_OVERFLOW_VISIBLE)
	{
		return cur_clip;
	}

	int use_viewport = layout_overflow_scrolls(l, 0) || layout_overflow_scrolls(l, 1);

	flv_rect box = use_viewport ? flv_rect_make(r.x, r.y, vp_w, vp_h) : r;

	return flv_rect_intersect(cur_clip, box);
}

/* ------------------------------------------------------------------ */
/*  layout_draw                                                       */
/* ------------------------------------------------------------------ */

/*
 * layout_draw - Render the layout, its children, and its scrollbars.
 *
 * Steps:
 *   1. Compute the content extent (may exceed the rect).
 *   2. Resolve scrollbar visibility (two-pass).
 *   3. Clamp scroll offsets to the new content size.
 *   4. Compute the effective clip rect (depends on overflow mode).
 *   5. Iterate children, place each one according to the sizing mode,
 *      and draw it clipped to the effective clip.
 *   6. Draw the scrollbars.
 *
 * Scroll offsets are stored on the layout and updated by the scrollbar
 * callbacks and by ensure_visible(). This function only *clamps* them
 * so that a content shrink never leaves the view showing empty space
 * past the content.
 */
static void layout_draw(flv_widget *base, flv_canvas *c)
{
	flv_layout *l = (flv_layout *)base;
	flv_rect outer = l->base.rect;
	if (outer.w <= 0 || outer.h <= 0) return;

	const flv_widget_state *state = flv_widget_get_state(base);

	/*
	 * Optional background fill. The theme state decides. With default flv_style_default()
	 * The fill is a no-op (default fg/bg, no attrs); with a solid style it paints, and
	 * with FLV_COLOR_TRANSPARENT it inherits from the parent cell.
	 */
	flv_canvas_fill(c, outer, ' ', state->bg);

	/*
	 * Optional border. When the theme state has a border enabled, draw it around the
	 * outer rect and shrink the content rect by one cell on each side. The default
	 * flv_border_none() means this whole block is a no-op for the  historical
	 * "transparent div" behavior.
	 */
	flv_rect r = outer;

	if (state->border.enabled && outer.w > 2 && outer.h > 2)
	{
		flv_canvas_put(  c, outer.x,             outer.y,                          \
			state->border.tl, state->border_color);
		flv_canvas_put(  c, outer.x + outer.w-1, outer.y,                          \
			state->border.tr, state->border_color);
		flv_canvas_put(  c, outer.x,             outer.y + outer.h-1,              \
			state->border.bl, state->border_color);
		flv_canvas_put(  c, outer.x + outer.w-1, outer.y + outer.h-1,              \
			state->border.br, state->border_color);
		flv_canvas_hline(c, outer.x + 1,         outer.y, outer.w - 2,             \
			state->border.h, state->border_color);
		flv_canvas_hline(c, outer.x + 1,         outer.y + outer.h-1, outer.w - 2, \
			state->border.h, state->border_color);
		flv_canvas_vline(c, outer.x,             outer.y + 1, outer.h - 2,         \
			state->border.v, state->border_color);
		flv_canvas_vline(c, outer.x + outer.w-1, outer.y + 1, outer.h - 2,         \
			state->border.v, state->border_color);

		r = flv_rect_make(outer.x + 1, outer.y + 1, outer.w - 2, outer.h - 2);
	}

	int content_w, content_h, cell_main;
	layout_content_extent(l, &content_w, &content_h, &cell_main);

	int has_hbar, has_vbar, vp_w, vp_h;
	layout_resolve_scrollbars(l, content_w, content_h, &has_hbar, &has_vbar, &vp_w, &vp_h);

	/* Clamp scroll offsets to the current content extents. */
	int max_scroll_x = content_w - vp_w;
	int max_scroll_y = content_h - vp_h;
	if (max_scroll_x < 0) max_scroll_x = 0;
	if (max_scroll_y < 0) max_scroll_y = 0;
	if (l->scroll_x < 0) l->scroll_x = 0;
	if (l->scroll_y < 0) l->scroll_y = 0;
	if (l->scroll_x > max_scroll_x) l->scroll_x = max_scroll_x;
	if (l->scroll_y > max_scroll_y) l->scroll_y = max_scroll_y;

	flv_rect old_clip = flv_canvas_rect(c);
	flv_rect draw_clip = layout_clip_for(l, old_clip, vp_w, vp_h);

	int main_is_y = (l->dir == FLV_LAYOUT_VERTICAL);
	int main_overflow  = layout_overflow_scrolls(l, main_is_y);
	int cross_overflow = layout_overflow_scrolls(l, !main_is_y);

	int scroll_main = main_is_y ? l->scroll_y : l->scroll_x;
	int scroll_cross = main_is_y ? l->scroll_x : l->scroll_y;

	/* Cursor along the main axis: content coordinates. */
	int main_pos = 0;
	int cross_size = main_is_y ? vp_w : vp_h;   /* viewport on cross axis */

	for (int i = 0; i < l->nchildren; i++)
	{
		flv_widget *child = l->children[i];
		flv_margin m = flv_widget_effective_margin(child, l->child_margin);

		/* Main-axis position and size. */
		int main_before, main_extent;
		if (main_overflow)
		{
			main_before = main_pos + m.top;  /* m.top is "leading" */
			if (!main_is_y) main_before = main_pos + m.left;
			main_extent = main_is_y ? (child->rect.h ? child->rect.h : 3)
				: (child->rect.w ? child->rect.w : 3);
			main_pos = main_before + main_extent + (main_is_y ? m.bottom : m.right)
				+ l->spacing;
		}
		else
		{
			main_before = main_pos + (main_is_y ? m.top : m.left);
			main_extent = cell_main - (main_is_y ? m.top + m.bottom : m.left + m.right);
			if (main_extent < 1) main_extent = 1;
			main_pos += cell_main + l->spacing;
		}

		/* Cross-axis position and size. */
		int cross_avail_inner = cross_size - (main_is_y ? m.left + m.right : m.top
			+ m.bottom);
		if (cross_avail_inner < 0) cross_avail_inner = 0;

		int cross_extent;
		if (cross_overflow || !l->stretch_width)
		{
			cross_extent = main_is_y ? child->rect.w : child->rect.h;
			/* Widget without intrinsic size: fall back to the viewport extent
			 * so it remains visible instead of collapsing to 0 cells. Matches
			 * layout_content_extent's `if (content_w == 0) content_w = r.w;`
			 * fallback for the all-children-have-zero case. */
			if (cross_extent < 1)
				cross_extent = cross_avail_inner;
		}
		else
			cross_extent = cross_avail_inner;

		if (cross_extent > cross_avail_inner && !cross_overflow)
			cross_extent = cross_avail_inner;

		int cross_before = main_is_y ? m.left : m.top;
		int extra = cross_avail_inner - cross_extent;
		if (extra > 0 && !l->stretch_width)
		{
			if (child->align == FLV_ALIGN_CENTER) cross_before += extra / 2;
			else if (child->align == FLV_ALIGN_RIGHT
				|| child->align == FLV_ALIGN_BOTTOM)
			{
				cross_before += extra;
			}
		}

		/* Compose absolute rect (viewport-relative - scroll). */
		int abs_main  = (main_is_y ? r.y : r.x) + main_before  - scroll_main;
		int abs_cross = (main_is_y ? r.x : r.y) + cross_before - scroll_cross;

		if (main_is_y)
			child->rect = flv_rect_make(abs_cross, abs_main, cross_extent, main_extent);
		else
			child->rect = flv_rect_make(abs_main, abs_cross, main_extent, cross_extent);

		/* Visibility test against the draw clip. */
		if (child->rect.x + child->rect.w > draw_clip.x && \
			child->rect.x < draw_clip.x + draw_clip.w && \
			child->rect.y + child->rect.h > draw_clip.y && \
			child->rect.y < draw_clip.y + draw_clip.h)
		{
			flv_canvas_set_rect(c, draw_clip);
			flv_widget_draw(child, c);
			flv_canvas_set_rect(c, old_clip);
		}
	}

	/* Draw scrollbars last, so they sit on top of any child pixels. */
	if (has_vbar && l->vscroll)
	{
		l->vscroll->base.rect = flv_rect_make(r.x + r.w - 1, r.y, 1, vp_h);
		flv_scrollbar_set_state(l->vscroll, content_h, vp_h, l->scroll_y);
		flv_widget_draw((flv_widget *)l->vscroll, c);
	}
	if (has_hbar && l->hscroll)
	{
		l->hscroll->base.rect = flv_rect_make(r.x, r.y + r.h - 1, vp_w, 1);
		flv_scrollbar_set_state(l->hscroll, content_w, vp_w, l->scroll_x);
		flv_widget_draw((flv_widget *)l->hscroll, c);
	}
}

/*
 * flv_layout_ensure_visible - Scroll so `child` is fully visible.
 *
 * No-op when the axis is not AUTO/SCROLL, when the layout has no
 * rect yet (before the first draw the child positions are unknown),
 * or when `child` is not in this layout.
 *
 * The Y and X axes are handled independently. If the child fits in
 * both viewports, both offsets are left untouched. If not, each
 * offset is clamped to the range [0, content - viewport].
 */
void flv_layout_ensure_visible(flv_layout *l, flv_widget *child)
{
	if (!l || !child) return;
	flv_rect r = l->base.rect;
	if (r.w <= 0 || r.h <= 0) return;

	/* Find the child; bail out if not ours. */
	int idx = -1;
	for (int i = 0; i < l->nchildren; i++)
		if (l->children[i] == child) { idx = i; break; }
	if (idx < 0) return;

	int content_w, content_h, cell_main;
	layout_content_extent(l, &content_w, &content_h, &cell_main);

	int vp_w, vp_h;
	layout_resolve_scrollbars(l, content_w, content_h,
							  NULL, NULL, &vp_w, &vp_h);

	/*
	 * Compute the child's content-relative position. This is the
	 * same loop as in layout_draw, reduced to "just find where child
	 * would be at scroll=0".
	 */
	int main_is_y = (l->dir == FLV_LAYOUT_VERTICAL);
	int main_content = main_is_y ? content_h : content_w;
	int main_overflow = layout_overflow_scrolls(l, main_is_y);

	int main_pos = 0;
	int target_before = 0, target_size = 0;
	for (int i = 0; i <= idx; i++)
	{
		flv_widget *c = l->children[i];
		flv_margin m = flv_widget_effective_margin(c, l->child_margin);

		int before, size;
		if (main_overflow)
		{
			before = main_pos + (main_is_y ? m.top : m.left);
			size = main_is_y ? (c->rect.h ? c->rect.h : 3) : (c->rect.w ? c->rect.w : 3);
			main_pos = before + size + (main_is_y ? m.bottom : m.right) + l->spacing;
		}
		else
		{
			before = main_pos + (main_is_y ? m.top : m.left);
			size = cell_main - (main_is_y ? m.top + m.bottom : m.left + m.right);
			if (size < 1) size = 1;
			main_pos += cell_main + l->spacing;
		}
		if (i == idx) { target_before = before; target_size = size; }
	}

	/* Main axis: clamp the offset to bring [before, before+size) into view. */
	int *main_offset = main_is_y ? &l->scroll_y : &l->scroll_x;
	int main_view = main_is_y ? vp_h : vp_w;

	if (target_before - *main_offset < 0)
		*main_offset = target_before;
	else if (target_before + target_size - *main_offset > main_view)
		*main_offset = target_before + target_size - main_view;

	int max_main = main_content - main_view;
	if (max_main < 0) max_main = 0;
	if (*main_offset < 0) *main_offset = 0;
	if (*main_offset > max_main) *main_offset = max_main;

	/*
	 * Cross axis: content-sized cross axis has no per-child offset
	 * bookkeeping here because each child has its own cross position.
	 * We only handle the common case: content wider (or taller) than
	 * the viewport, and the child's cross extent falls partly outside
	 * the current scroll window. We do a simple "scroll enough to show
	 * the child's leading edge" which is what users expect for form
	 * fields in a horizontal layout.
	 */
	int cross_is_horizontal = (l->dir == FLV_LAYOUT_VERTICAL);
	int cross_content = cross_is_horizontal ? content_w : content_h;
	int cross_view = cross_is_horizontal ? vp_w : vp_h;
	int cross_overflow      = layout_overflow_scrolls(l, !main_is_y);
	int *cross_offset = cross_is_horizontal ? &l->scroll_x : &l->scroll_y;

	if (cross_overflow)
	{
		/* Compute the child's cross extent in content coordinates. */
		flv_margin m = flv_widget_effective_margin(child, l->child_margin);
		int cross_before = cross_is_horizontal ? m.left : m.top;
		int cross_size = cross_is_horizontal ? child->rect.w : child->rect.h;
		if (cross_size > 0)
		{
			if (cross_before - *cross_offset < 0)
				*cross_offset = cross_before;
			else if (cross_before + cross_size - *cross_offset > cross_view)
				*cross_offset = cross_before + cross_size - cross_view;
		}
		int max_cross = cross_content - cross_view;
		if (max_cross < 0) max_cross = 0;
		if (*cross_offset < 0) *cross_offset = 0;
		if (*cross_offset > max_cross) *cross_offset = max_cross;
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
	flv_layout_ensure_visible(l, l->children[idx]);
}

static void layout_focus_last(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	int idx = layout_next_tab_stop(l, l->nchildren, -1);
	if (idx < 0) return;
	l->focused_index = idx;
	flv_widget_set_focused(l->children[idx], 1);
	flv_layout_ensure_visible(l, l->children[idx]);
}

static void layout_focus_clear(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	if (l->focused_index >= 0 && l->focused_index < l->nchildren) {
		flv_widget_set_focused(l->children[l->focused_index], 0);
	}
	l->focused_index = -1;
}

/*
 * layout_focus_child - Focus a specific direct child of the layout.
 *
 * This is the focus_child vtable hook, called by flv_widget_focus_path()
 * when it needs to route focus through the layout to a deeper descendant
 * (e.g. from flv_form_report_validity to an invalid textbox nested in
 * a row layout).
 *
 * Delegates the bookkeeping to flv_widget_focus_direct_child(), then
 * calls flv_layout_ensure_visible() so the newly focused child is
 * scrolled into view when the relevant axis is AUTO/SCROLL. This is
 * what makes "submit an invalid form" work in a scrolled layout: the
 * first invalid field becomes visible without the caller having to
 * scroll manually.
 */
static int layout_focus_child(flv_widget *self, flv_widget *child)
{
	flv_layout *l = (flv_layout *)self;
	int r = flv_widget_focus_direct_child(l->children, l->nchildren,
										  &l->focused_index, child);
	if (r)
		flv_layout_ensure_visible(l, child);
	return r;
}

/*
 * layout_handle_key - Process keyboard input.
 *
 * - Ignores keys if the layout is disabled or empty.
 * - Offers the key to the focused child first (so a textbox inside a
 *   row layout consumes its own keys before the layout tries).
 * - Tab / Shift-Tab cycle focus, honoring wrap_focus.
 * - Up / Down move focus, falling back to a 1-row scroll when there is
 *   no focusable child in that direction.
 * - Page Up / Page Down scroll by one viewport height.
 * - Home / End focus first / last AND scroll to top / bottom.
 *
 * Every focus move calls flv_layout_ensure_visible() so the layout
 * auto-scrolls to reveal the newly focused child. This is what makes
 * arrow-key navigation usable in a layout taller than its rect.
 */
static int layout_handle_key(flv_widget *base, int key)
{
	flv_layout *l = (flv_layout *)base;
	if (!base->enabled) return 0;
	if (l->nchildren == 0) return 0;

	/* Give the focused child first crack at the key. */
	if (l->focused_index >= 0 && l->focused_index < l->nchildren)
	{
		if (flv_widget_handle_key(l->children[l->focused_index], key))
			return 1;
	}

	/* --- Tab / Shift-Tab (with optional wrap) --- */
	if (key == flv_global_keys.focus_next || key == flv_global_keys.focus_prev)
	{
		int dir  = (key == flv_global_keys.focus_next) ? +1 : -1;
		int next = layout_next_tab_stop(l, l->focused_index, dir);
		if (next < 0 && l->wrap_focus)
			next = layout_next_tab_stop(l, dir > 0 ? -1 : l->nchildren, dir);
		if (next < 0) return 0;   /* no wrap and at boundary: bubble up */

		if (l->focused_index >= 0 && l->focused_index < l->nchildren)
			flv_widget_set_focused(l->children[l->focused_index], 0);
		l->focused_index = next;
		flv_widget_set_focused(l->children[next], 1);
		flv_layout_ensure_visible(l, l->children[next]);
		return 1;
	}

	/*
	 * Compute the scroll bounds once; every scroll branch below uses
	 * them. We only need the main axis (Y for VERTICAL, X for HORIZONTAL)
	 * because directional scrolling in a layout is a main-axis concept
	 * (cross-axis scrolling is done via the scrollbar or Shift+wheel,
	 * not via arrow keys).
	 */
	int main_is_y = (l->dir == FLV_LAYOUT_VERTICAL);

	int content_w, content_h;
	layout_content_extent(l, &content_w, &content_h, NULL);
	int vp_w, vp_h;
	layout_resolve_scrollbars(l, content_w, content_h, NULL, NULL, &vp_w, &vp_h);

	int main_view = main_is_y ? vp_h : vp_w;
	int main_content = main_is_y ? content_h : content_w;
	int max_main = main_content - main_view;
	if (max_main < 0) max_main = 0;
	int *scroll_main = main_is_y ? &l->scroll_y : &l->scroll_x;

	/* --- Up / Down: directional focus, scroll fallback --- */
	if (key == flv_global_keys.focus_up || key == flv_global_keys.focus_down)
	{
		int dir  = (key == flv_global_keys.focus_down) ? +1 : -1;
		int next = layout_next_tab_stop(l, l->focused_index, dir);
		if (next < 0 && l->wrap_focus)
			next = layout_next_tab_stop(l, dir > 0 ? -1 : l->nchildren, dir);

		if (next >= 0)
		{
			if (l->focused_index >= 0 && l->focused_index < l->nchildren)
				flv_widget_set_focused(l->children[l->focused_index], 0);
			l->focused_index = next;
			flv_widget_set_focused(l->children[next], 1);
			flv_layout_ensure_visible(l, l->children[next]);
			return 1;
		}
		/* No focusable child that way: scroll by one cell. */
		if (dir > 0 && *scroll_main < max_main) { (*scroll_main)++; return 1; }
		if (dir < 0 && *scroll_main > 0)       { (*scroll_main)--; return 1; }
		return 0;
	}

	/* --- Page Up / Page Down: scroll by one viewport --- */
	if (key == flv_global_keys.focus_page_up)
	{
		*scroll_main -= main_view;
		if (*scroll_main < 0) *scroll_main = 0;
		return 1;
	}
	if (key == flv_global_keys.focus_page_down)
	{
		*scroll_main += main_view;
		if (*scroll_main > max_main) *scroll_main = max_main;
		return 1;
	}

	/* --- Home / End: focus first / last, and scroll to top / bottom --- */
	if (key == flv_global_keys.focus_first)
	{
		int idx = layout_next_tab_stop(l, -1, +1);
		if (idx >= 0 && l->focused_index != idx)
		{
			if (l->focused_index >= 0 && l->focused_index < l->nchildren)
				flv_widget_set_focused(l->children[l->focused_index], 0);
			l->focused_index = idx;
			flv_widget_set_focused(l->children[idx], 1);
			flv_layout_ensure_visible(l, l->children[idx]);
		}
		*scroll_main = 0;
		return 1;
	}
	if (key == flv_global_keys.focus_last)
	{
		int idx = layout_next_tab_stop(l, l->nchildren, -1);
		if (idx >= 0 && l->focused_index != idx)
		{
			if (l->focused_index >= 0 && l->focused_index < l->nchildren)
				flv_widget_set_focused(l->children[l->focused_index], 0);
			l->focused_index = idx;
			flv_widget_set_focused(l->children[idx], 1);
			flv_layout_ensure_visible(l, l->children[idx]);
		}
		*scroll_main = max_main;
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
	int redraw = 0;

	if (!base->enabled) return 0;

	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		int old = base->hovered;
		base->hovered = flv_rect_contains(base->rect, x, y);
		if (old != base->hovered) redraw = 1;
	}

	/*
	 * Scrollbars take priority: they own the right column / bottom
	 * row of the layout rect. A drag on the thumb must reach them
	 * before any child whose rect happens to overlap the same pixel
	 * (which only happens on a very narrow layout, but is a real
	 * case in a horizontal form row).
	 */
	if (l->vscroll &&
		flv_widget_handle_mouse((flv_widget *)l->vscroll, ev, x, y))
		redraw = 1;
	if (l->hscroll &&
		flv_widget_handle_mouse((flv_widget *)l->hscroll, ev, x, y))
		redraw = 1;

	if (ev == FLV_MOUSE_EVENT_CLICK)
	{
		for (int i = 0; i < l->nchildren; i++)
		{
			if (flv_rect_contains(l->children[i]->rect, x, y))
			{
				if (l->focused_index != i)
				{
					if (l->focused_index >= 0 && l->focused_index < l->nchildren)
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
			redraw = 1;
	}
	return redraw;
}

/*
 * layout_destroy - Free the layout and its internal array.
 * Does not destroy the children (the caller owns them).
 */
static void layout_destroy(flv_widget *base)
{
	flv_layout *l = (flv_layout *)base;
	if (l->hscroll) flv_widget_destroy((flv_widget *)l->hscroll);
	if (l->vscroll) flv_widget_destroy((flv_widget *)l->vscroll);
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

	l->overflow_x   = FLV_OVERFLOW_HIDDEN;
	l->overflow_y   = FLV_OVERFLOW_HIDDEN;
	l->scroll_x     = 0;
	l->scroll_y     = 0;
	l->hscroll      = NULL;
	l->vscroll      = NULL;
	l->wrap_focus   = 0;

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

/*
 * on_layout_hscroll / on_layout_vscroll - Scrollbar change callbacks.
 *
 * The internal scrollbars notify the layout when the user drags the
 * thumb or scrolls with the wheel. We store the offset back into
 * l->scroll_x / l->scroll_y; the next layout_draw() clamps it to the
 * current content extent (no need to clamp here: the caller is a
 * user gesture, and layout_draw is about to run before any other
 * observer reads the offset).
 */
static void on_layout_vscroll(void *user, int new_offset)
{
	flv_layout *l = (flv_layout *)user;
	l->scroll_y = new_offset;
}
static void on_layout_hscroll(void *user, int new_offset)
{
	flv_layout *l = (flv_layout *)user;
	l->scroll_x = new_offset;
}

/*
 * layout_set_overflow_axis - Shared implementation for
 * flv_layout_set_overflow_x / _y and flv_layout_set_overflow.
 *
 * `is_y` selects the axis: 0 = X (horizontal), 1 = Y (vertical).
 *
 * Behavior:
 *   - Writes the new mode to l->overflow_x or l->overflow_y.
 *   - If the new mode is AUTO or SCROLL and the corresponding
 *     scrollbar does not exist, allocates it with the right
 *     orientation and callback.
 *   - If the new mode is VISIBLE or HIDDEN and the scrollbar exists,
 *     destroys it and resets the scroll offset for that axis to 0
 *     (a HIDDEN layout never scrolls, so any previous offset is
 *     meaningless).
 *   - Idempotent: same mode -> same mode returns immediately.
 */
static void layout_set_overflow_axis(flv_layout *l, int is_y, flv_overflow mode)
{
	flv_overflow  *slot  = is_y ? &l->overflow_y : &l->overflow_x;
	flv_scrollbar **bar  = is_y ? &l->vscroll : &l->hscroll;
	int           *off   = is_y ? &l->scroll_y : &l->scroll_x;

	if (*slot == mode) return;
	*slot = mode;

	int want_bar = mode_scrolls(mode);
	if (want_bar && !*bar)
	{
		*bar = flv_scrollbar_new(
			is_y ? FLV_SCROLLBAR_VERTICAL : FLV_SCROLLBAR_HORIZONTAL,
			is_y ? on_layout_vscroll     : on_layout_hscroll,
			l);
	}
	else if (!want_bar && *bar)
	{
		flv_widget_destroy((flv_widget *)*bar);
		*bar = NULL;
		*off = 0;
	}
}

void flv_layout_set_overflow_x(flv_layout *l, flv_overflow mode)
{
	if (!l) return;
	layout_set_overflow_axis(l, 0, mode);
}

void flv_layout_set_overflow_y(flv_layout *l, flv_overflow mode)
{
	if (!l) return;
	layout_set_overflow_axis(l, 1, mode);
}

/*
 * flv_layout_set_overflow - Set both axes in one call.
 *
 * Convenience for the common "configure once at construction" case:
 *
 *     flv_layout_set_overflow(l, FLV_OVERFLOW_HIDDEN, FLV_OVERFLOW_AUTO);
 *
 * Equivalent to calling flv_layout_set_overflow_x() then
 * flv_layout_set_overflow_y(); both axes resolve independently.
 */
void flv_layout_set_overflow(flv_layout *l, flv_overflow overflow_x,
							 flv_overflow overflow_y)
{
	if (!l) return;
	layout_set_overflow_axis(l, 0, overflow_x);
	layout_set_overflow_axis(l, 1, overflow_y);
}

/*
 * flv_layout_focus - Move focus to the child at `index` (-1 clears).
 *
 *   - index == -1 clears focus without scrolling.
 *   - Same-index refocus is a no-op if the child is already focused;
 *     if the flag was cleared externally, we re-focus (stale fix).
 *   - On a real move, un-focus old, set new, ensure_visible(new).
 */
flv_error flv_layout_focus(flv_layout *l, int index)
{
	if (!l) return FLV_INVALID_ARG;
	if (index < -1 || index >= l->nchildren) return FLV_INVALID_ARG;

	if (index == l->focused_index)
	{
		if (index < 0) return FLV_OK;
		if (l->children[index]->focused) return FLV_OK;
		/* else stale: fall through and really focus */
	}

	if (l->focused_index >= 0 && l->focused_index < l->nchildren)
		flv_widget_set_focused(l->children[l->focused_index], 0);

	l->focused_index = index;

	if (index >= 0)
	{
		flv_widget_set_focused(l->children[index], 1);
		flv_layout_ensure_visible(l, l->children[index]);
	}
	return FLV_OK;
}

int flv_layout_get_focused(const flv_layout *l)
{
	if (!l) return -1;
	if (l->focused_index >= 0 && l->focused_index < l->nchildren)
	{
		if (l->children[l->focused_index]->focused)
			return l->focused_index;
	}
	/* Recompute if l->focused_index is stale. */
	for (int i = 0; i < l->nchildren; i++)
		if (l->children[i]->focused) return i;
	return -1;
}

static flv_error layout_focus_step(flv_layout *l, int dir)
{
	if (!l) return FLV_INVALID_ARG;
	int next = layout_next_tab_stop(l, l->focused_index, dir);
	if (next < 0 && l->wrap_focus)
		next = layout_next_tab_stop(l, dir > 0 ? -1 : l->nchildren, dir);
	if (next < 0) return FLV_END;
	return flv_layout_focus(l, next);
}

flv_error flv_layout_focus_next(flv_layout *l) { return layout_focus_step(l, +1); }
flv_error flv_layout_focus_prev(flv_layout *l) { return layout_focus_step(l, -1); }

void flv_layout_set_wrap_focus(flv_layout *l, int wrap)
{
	if (!l) return;
	l->wrap_focus = wrap ? 1 : 0;
}

flv_error flv_layout_remove_child(flv_layout *l, flv_widget *child)
{
	if (!l || !child) return FLV_INVALID_ARG;

	int idx = -1;
	for (int i = 0; i < l->nchildren; i++)
		if (l->children[i] == child) { idx = i; break; }
	if (idx < 0) return FLV_INVALID_ARG;

	int was_focused = (idx == l->focused_index);
	if (child->focused) flv_widget_set_focused(child, 0);

	memmove(&l->children[idx], &l->children[idx + 1],
			(size_t)(l->nchildren - idx - 1) * sizeof(flv_widget *));
	l->nchildren--;

	if (was_focused)
		l->focused_index = -1;
	else if (l->focused_index > idx)
		l->focused_index--;

	/*
	 * Removing a child shrinks the content. Clamp now rather than
	 * waiting for the next draw, so an app that queries scroll_x/y
	 * between the remove and the redraw never sees an out-of-range
	 * offset.
	 */
	layout_clamp_scroll(l);
	return FLV_OK;
}

void flv_layout_clear(flv_layout *l)
{
	if (!l) return;
	for (int i = 0; i < l->nchildren; i++)
		if (l->children[i]->focused)
			flv_widget_set_focused(l->children[i], 0);
	l->nchildren     = 0;
	l->focused_index = -1;
	l->scroll_x      = 0;
	l->scroll_y      = 0;
}
