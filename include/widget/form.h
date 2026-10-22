#ifndef FLAVOR_FORM_H
#define FLAVOR_FORM_H

#include "widget.h"
#include "scrollbar.h"

/*
 * widget/form.h - Vertical form container with scrolling.
 *
 * A form stacks its children vertically, stretching each one to the
 * full available width. It is designed for data-entry UIs: a column
 * of labeled inputs and buttons.
 *
 * Difference from flv_layout(VERTICAL):
 *   - A layout divides the available height evenly among children.
 *   - A form gives each child the height it already has (defaulting
 *     to 3 cells if unset), letting the column grow naturally.
 *
 *   Use a layout when children should share space equally (two
 *   panels side by side). Use a form when children have their own
 *   natural heights (input fields, buttons, labels).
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

typedef struct flv_form {
	flv_widget   base;
	flv_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;
	int          margin;        /* outer margin (top and left)  */
	int          spacing;       /* gap between children         */

	int            scroll_top;
	flv_scrollbar *scrollbar;
} flv_form;

/*
 * flv_form_new - Allocate an empty form. Returns NULL on OOM.
 */
flv_form *flv_form_new(void);

/*
 * flv_form_add - Append a child widget.
 * Does not take ownership. The first child added receives focus.
 */
void flv_form_add(flv_form *f, flv_widget *child);

/*
 * flv_form_config - Set margin and spacing, in cells.
 */
void flv_form_config(flv_form *f, int margin, int spacing);

#endif /* FLAVOR_FORM_H */
