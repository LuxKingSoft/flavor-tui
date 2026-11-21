#ifndef FLAVOR_FORM_H
#define FLAVOR_FORM_H

#include "widget.h"
#include "scrollbar.h"

/*
 * widget/form.h - Vertical form container with scrolling and theming.
 *
 * Per-child `margin` and `align` are respected exactly like in
 * flv_layout. `stretch_width` is a form-level policy:
 *   - 1 (default): all children stretch to the available width.
 *   - 0          : children use their own rect.w and align positions
 *                  them (per-child) within the slot.
 *
 * Child margin:
 *   The form does NOT apply any internal padding of its own. To leave
 *   space between the form's border and its children, configure a
 *   default `child_margin`. It is applied uniformly on all four sides
 *   of every child. Default value is 0 (no padding beyond the
 *   children's own margins).
 *
 *   A specific child can override the default per side by setting its
 *   own `margin` fields. For any side where the child's margin is
 *   non-zero, that value wins; sides left at zero fall back to
 *   `child_margin`. Examples with child_margin = 1:
 *
 *     child->margin = {0, 0, 0, 0}  -> effective {1, 1, 1, 1}
 *     child->margin = {0, 0, 0, 3}  -> effective {1, 1, 1, 3}
 *     child->margin = {2, 0, 0, 1}  -> effective {2, 1, 1, 1}
 *
 *   The form's own external margin (how far it sits from its parent's
 *   edges) is controlled via the base widget's `margin` field, like
 *   every other widget. `child_margin` is unrelated to that.
 *
 * Scrolling:
 *   If the total height of the children exceeds the form's height,
 *   a scrollbar appears on the right edge. The form automatically
 *   adjusts scroll_top to keep the focused child visible when the
 *   user navigates with Tab.
 *
 * Focus:
 *   Tab cycles forward, Shift-Tab cycles backward. Other keys are
 *   forwarded to the focused child. Clicking on a child gives it
 *   focus automatically.
 */

typedef struct {
	flv_widget   base;
	flv_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;

	int          child_margin;    /* default margin for children (all sides)  */
	int          spacing;         /* gap between children         */

	int            scroll_top;
	flv_scrollbar *scrollbar;

	/* --- Layout configuration ------------------------------------ */
	int            stretch_width; /* default 1 */
} flv_form;

/*
 * flv_form_new - Allocate an empty form. Returns NULL on OOM.
 */
flv_form *flv_form_new(void);

/*
 * flv_form_add - Append a child widget.
 *
 * Does not take ownership. Returns:
 *   FLV_OK          on success
 *   FLV_INVALID_ARG if f or child is NULL
 *   FLV_NO_MEMORY   if the internal children array cannot grow
 *
 * The caller MUST check the return value:
 * a failure leaves the form unmodified (no partial state).
 */
flv_error flv_form_add(flv_form *f, flv_widget *child);

/*
 * flv_form_config - Set the default child margin and inter-child spacing.
 *
 * `child_margin` is applied uniformly to all four sides of every child,
 * unless the child overrides a side with its own non-zero margin.
 * `spacing` is the gap between consecutive children, added on top of
 * each child's bottom and top effective margins.
 *
 * Both values are in cells. Zero is valid for both.
 */
void flv_form_config(flv_form *f, int child_margin, int spacing);

/*
 * flv_form_set_child_margin - Set only the default child margin,
 * leaving spacing unchanged.
 */
void flv_form_set_child_margin(flv_form *f, int margin);

/*
 * flv_form_set_stretch - Configure stretching and alignment behavior.
 *
 * If stretch_width is 1, the align parameter is ignored.
 */
void flv_form_set_stretch(flv_form *f, int stretch_width);

#endif /* FLAVOR_FORM_H */
