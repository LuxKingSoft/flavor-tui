#ifndef FLAVOR_LAYOUT_H
#define FLAVOR_LAYOUT_H

#include "core/error.h"
#include "widget.h"
#include "widget/scrollbar.h"

/*
 * widget/layout.h - Vertical or horizontal layout container.
 *
 * A layout stacks (VERTICAL) or flows (HORIZONTAL) its children,
 * applying per-child margins, inter-child spacing and alignment. It
 * supports CSS-like per-axis overflow via `overflow_x` / `overflow_y`:
 *
 *   VISIBLE  children draw outside the rect; only the ancestor's clip
 *            applies (rarely useful; matches CSS default).
 *   HIDDEN   children are clipped to the layout rect. No scrollbar.
 *            This is the default and reproduces the historical
 *            "equal cells, clipped" behavior.
 *   AUTO     children keep their intrinsic extent, the layout clips
 *            to the viewport and shows a scrollbar when (and only
 *            when) the content overflows on that axis.
 *   SCROLL   same as AUTO, but the scrollbar is always present.
 *
 * The default (HIDDEN/HIDDEN, stretch_width=1) behavior is: a plain
 * container that divides its rect evenly among children.
 *
 * Child margin:
 *   The layout does NOT apply any internal padding of its own. To leave
 *   space around every child, configure a default `child_margin`. It is
 *   applied uniformly on all four sides of every child. Default 0.
 *
 *   A specific child can override the default per side by setting its
 *   own `margin` fields. For any side where the child's margin is
 *   non-zero, that value wins; sides left at zero fall back to
 *   `child_margin`. Examples with child_margin = 1:
 *
 *     child->margin = {0, 0, 0, 0}  -> effective {1, 1, 1, 1}
 *     child->margin = {0, 0, 0, 3}  -> effective {1, 1, 1, 3}
 *
 *   The layout's own external margin (how far it sits from its parent's
 *   edges) is controlled via the base widget's `margin` field, like
 *   every other widget. `child_margin` never affects where the layout
 *   itself is placed; it only affects the placement of the layout's
 *   children within the layout's own rect.
 *
 * Spacing:
 *   `spacing` is an additional gap between consecutive children, on top
 *   of their effective margins. In a vertical layout the gap is
 *   horizontal gap = prev.right_margin + next.left_margin + spacing; in
 *   a vertical layout it is prev.bottom_margin + next.top_margin +
 *   spacing. This mirrors `flv_form`'s behavior, so switching between
 *   form and layout does not change the spacing semantics.
 *
 * Layout hints on children (margin, align) are respected:
 *   - child_margin / child->margin reduce the slot the child can
 *     occupy on all four sides.
 *   - align positions the child within its slot when stretch_width=0.
 *
 * stretch_width:
 *   1 (default): children fill the available cross-axis extent
 *                (minus margins).
 *   0          : children use their own rect (clamped to the slot)
 *                and align positions them within it. For a horizontal
 *                layout this applies to height instead.
 */

typedef enum {
	FLV_LAYOUT_VERTICAL,
	FLV_LAYOUT_HORIZONTAL
} flv_layout_dir;

/*
 * flv_overflow - Per-axis overflow policy.
 *
 * Matches the CSS `overflow-x` / `overflow-y` properties, with one
 * adaptation: because a layout's children in "equal cells" mode are
 * always exactly the size of their slot, VISIBLE and HIDDEN behave
 * identically in that mode (there is no slack for a child to spill
 * into). They differ only in "content-sized" mode (AUTO/SCROLL on
 * the same axis), where a child's intrinsic size may exceed its slot.
 *
 *   FLV_OVERFLOW_VISIBLE:
 *     No additional clipping. Children draw wherever their own rect
 *     puts them; the ancestor's clip (typically the enclosing window)
 *     is the only limit. Content may visually overlap siblings and
 *     extend into the layout's margins. This is the CSS default.
 *
 *   FLV_OVERFLOW_HIDDEN (default for new layouts):
 *     Clip everything to the layout's rect. Content that does not
 *     fit is silently cut. No scrollbar. This is the safe default:
 *     a misconfigured child cannot bleed into the parent's chrome.
 *
 *   FLV_OVERFLOW_AUTO:
 *     Content-sized axis + clip to viewport + scrollbar when (and
 *     only when) the content extent exceeds the viewport. The
 *     scrollbar reserves one cell on that axis when present, which
 *     may in turn trigger the other axis's AUTO scrollbar (standard
 *     two-pass resolution, same as browsers).
 *
 *   FLV_OVERFLOW_SCROLL:
 *     Same as AUTO, but the scrollbar is always present, even when
 *     the content fits. The track reserves its cell unconditionally.
 *     Useful when the app wants a stable layout that does not shift
 *     as children are added or removed.
 *
 * LIMITATION - per-axis clipping is not possible today:
 *   flv_canvas exposes a single clip rect, not separate X / Y clips.
 *   When one axis is AUTO/SCROLL and the other is VISIBLE, the
 *   VISIBLE axis is clipped too, because the viewport rect (which
 *   subtracts scrollbar cells on the AUTO axis) becomes the single
 *   clip source. Truly per-axis clipping would require drawing the
 *   children twice with different clips, doubling the draw cost for
 *   a rare configuration. The common combinations
 *   (VISIBLE/VISIBLE, HIDDEN/HIDDEN, AUTO/HIDDEN, HIDDEN/AUTO,
 *   AUTO/AUTO, SCROLL/ *) all behave correctly.
 *
 *   If you need content to visibly escape on the cross axis while
 *   the main axis scrolls, nest two layouts: outer HIDDEN on both
 *   axes to establish the clip, inner SCROLL/AUTO only on the main
 *   axis (the inner cross axis will be HIDDEN, so it will not
 *   escape... ) -- or simply accept the clip and document it in
 *   your app's design.
 */
typedef enum {
	FLV_OVERFLOW_VISIBLE = 0,
	FLV_OVERFLOW_HIDDEN,
	FLV_OVERFLOW_AUTO,
	FLV_OVERFLOW_SCROLL
} flv_overflow;

typedef struct {
	flv_widget     base;
	flv_layout_dir dir;

	flv_widget   **children;
	int            nchildren;
	int            cap;

	int            focused_index;

	int            child_margin;   /* default margin for children (all sides) */
	int            spacing;        /* gap between consecutive children        */
	int            stretch_width;  /* default 1: cross axis fills             */

	/* --- Overflow (CSS-like, per axis) ----------------------------- */
	flv_overflow   overflow_x;    /* default HIDDEN */
	flv_overflow   overflow_y;    /* default HIDDEN */

	/* --- Scroll state (only meaningful for AUTO/SCROLL axes) ------- */
	int            scroll_x;      /* horizontal offset, cells */
	int            scroll_y;      /* vertical offset, cells   */
	flv_scrollbar *hscroll;       /* owned; NULL if overflow_x is VISIBLE/HIDDEN */
	flv_scrollbar *vscroll;       /* owned; NULL if overflow_y is VISIBLE/HIDDEN */

	/* --- Focus policy (needed by form wrapper) --------------------- */
	int            wrap_focus;    /* default 0: no wrap; parent wraps        */
} flv_layout;

/*
 * flv_layout_new - Allocate an empty layout with the given direction.
 * Returns NULL on OOM.
 */
flv_layout *flv_layout_new(flv_layout_dir dir);

/*
 * flv_layout_add - Append a child widget.
 * Does not take ownership. Returns FLV_OK, FLV_INVALID_ARG, or
 * FLV_NO_MEMORY. The first child added receives focus automatically.
 */
flv_error flv_layout_add(flv_layout *l, flv_widget *child);

/*
 * flv_layout_config - Set the default child margin and inter-child spacing.
 *
 * `child_margin` is applied uniformly to all four sides of every child,
 * unless the child overrides a side with its own non-zero margin.
 * `spacing` is the extra gap between consecutive children, added on top
 * of the children's effective margins (so a gap between two adjacent
 * children is `prev.bottom + next.top + spacing` in a vertical layout,
 * and `prev.right + next.left + spacing` in a horizontal one).
 *
 * Both values are in cells. Zero is valid for both.
 */
void flv_layout_config(flv_layout *l, int child_margin, int spacing);

/*
 * flv_layout_set_child_margin - Set only the default child margin,
 * leaving spacing unchanged.
 */
void flv_layout_set_child_margin(flv_layout *l, int margin);

/*
 * flv_layout_set_stretch - Configure whether children stretch.
 *
 *   1 (default): children fill the available cross-axis extent.
 *   0          : children keep their own size and use their per-child
 *                align to position themselves within the slot.
 */
void flv_layout_set_stretch(flv_layout *l, int stretch_width);

/*
 * flv_layout_set_wrap_focus - Wrap-around within the layout on Tab.
 *
 *   0 (default): boundary Tab returns FLV_END; parent container wraps.
 *   1          : Tab on last child jumps to first, and vice versa.
 */
void flv_layout_set_wrap_focus(flv_layout *l, int wrap);

/*
 * flv_layout_focus - Move focus to the child at `index` (-1 clears).
 *
 * Programmatic focus bypasses tab_stop and enabled on purpose
 * (mirrors flv_form_focus). Calls ensure_visible() so the new child
 * is scrolled into view if the layout is scrolled.
 */
flv_error flv_layout_focus(flv_layout *l, int index);

/*
 * flv_layout_get_focused - Return the focused child index, or -1.
 *
 * Recomputes if l->focused_index is stale (points to a child whose
 * focused flag was cleared externally).
 */
int flv_layout_get_focused(const flv_layout *l);

/*
 * flv_layout_focus_next / flv_layout_focus_prev
 *
 * Step focus by one tab-stoppable child. Respects wrap_focus.
 * Returns FLV_END at the boundary when wrap_focus is 0.
 */
flv_error flv_layout_focus_next(flv_layout *l);
flv_error flv_layout_focus_prev(flv_layout *l);

/*
 * flv_layout_remove_child / flv_layout_clear
 *
 * does NOT destroy children (caller owns them), clears focused flag
 * on the focused child, fires no callback.
 */
flv_error flv_layout_remove_child(flv_layout *l, flv_widget *child);
void      flv_layout_clear(flv_layout *l);

/*
 * flv_layout_ensure_visible - Scroll so `child` is fully visible.
 *
 * No-op if the axis's overflow is not AUTO/SCROLL, if the layout
 * has no rect yet (pre-first-draw), or if `child` is not in the
 * layout. Used by flv_layout_focus and by focus moves inside the
 * layout's key handler.
 */
void flv_layout_ensure_visible(flv_layout *l, flv_widget *child);

/*
 * flv_layout_set_overflow_x / flv_layout_set_overflow_y
 *
 * Configure per-axis overflow. Changing to/from AUTO/SCROLL allocates
 * or destroys the corresponding internal scrollbar. Idempotent.
 */
void flv_layout_set_overflow_x(flv_layout *l, flv_overflow mode);
void flv_layout_set_overflow_y(flv_layout *l, flv_overflow mode);

/*
 * flv_layout_set_overflow - Set both overflow axes in one call.
 *
 * Equivalent to:
 *
 *     flv_layout_set_overflow_x(l, overflow_x);
 *     flv_layout_set_overflow_y(l, overflow_y);
 *
 * Each axis is resolved independently: if one is AUTO/SCROLL and the
 * other is VISIBLE/HIDDEN, the scrollbar of the scrollable axis
 * reserves its cell before the non-scrollable axis is measured
 * (standard two-pass resolution, same as browsers). A subsequent
 * change to a single axis via flv_layout_set_overflow_x/y does not
 * re-apply the other axis; only the axis being changed is touched.
 *
 * Common configurations:
 *
 *     // Plain container, no scroll, clip children to rect (default).
 *     flv_layout_set_overflow(l, FLV_OVERFLOW_HIDDEN, FLV_OVERFLOW_HIDDEN);
 *
 *     // Vertical list: scroll on Y, clip on X (form-like).
 *     flv_layout_set_overflow(l, FLV_OVERFLOW_HIDDEN, FLV_OVERFLOW_AUTO);
 *
 *     // Code editor style: both axes scroll.
 *     flv_layout_set_overflow(l, FLV_OVERFLOW_AUTO, FLV_OVERFLOW_AUTO);
 *
 *     // Always-show scrollbars, stable layout.
 *     flv_layout_set_overflow(l, FLV_OVERFLOW_SCROLL, FLV_OVERFLOW_SCROLL);
 *
 * Idempotent per axis. Passing the same mode the layout already has
 * is a no-op (does not destroy/recreate the scrollbar).
 */
void flv_layout_set_overflow(flv_layout *l, flv_overflow overflow_x,
							 flv_overflow overflow_y);

#endif /* FLAVOR_LAYOUT_H */
