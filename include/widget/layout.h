#ifndef FLAVOR_LAYOUT_H
#define FLAVOR_LAYOUT_H

#include "core/error.h"
#include "widget.h"

/*
 * widget/layout.h - Vertical or horizontal layout container.
 *
 * A layout divides its rect evenly among its children, applying
 * per-child margins and inter-child spacing. It does not scroll,
 * clip beyond the parent rect, or handle overflow: if the children
 * do not fit, they are simply truncated to the available space.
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

typedef struct flv_layout {
	flv_widget     base;
	flv_layout_dir dir;

	flv_widget   **children;
	int            nchildren;
	int            cap;

	int            focused_index;

	int            child_margin;  /* default margin for children (all sides) */
	int            spacing;       /* gap between consecutive children         */
	int            stretch_width; /* default 1                                */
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

#endif /* FLAVOR_LAYOUT_H */
