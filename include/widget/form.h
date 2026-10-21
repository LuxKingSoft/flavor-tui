#ifndef FLAVOR_FORM_H
#define FLAVOR_FORM_H

#include "widget.h"

/*
 * widget/form.h - Vertical form container.
 *
 * A form stacks its children vertically, stretching each one to the
 * full available width. It is designed for data-entry UIs: a column
 * of labeled inputs and buttons.
 *
 * Difference from tui_layout(VERTICAL):
 *   - A layout divides the available height evenly among children.
 *   - A form gives each child the height it already has (defaulting
 *     to 3 cells if unset), letting the column grow naturally.
 *
 *   Use a layout when children should share space equally (two
 *   panels side by side). Use a form when children have their own
 *   natural heights (input fields, buttons, labels).
 *
 * Focus:
 *   Tab cycles forward, Shift-Tab cycles backward. Other keys are
 *   forwarded to the focused child. Clicking on a child gives it
 *   focus automatically.
 */

typedef struct tui_form {
	tui_widget   base;
	tui_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;
	int          margin;        /* outer margin (top and left)  */
	int          spacing;       /* gap between children         */
} tui_form;

/*
 * tui_form_new - Allocate an empty form. Returns NULL on OOM.
 */
tui_form *tui_form_new(void);

/*
 * tui_form_add - Append a child widget.
 * Does not take ownership. The first child added receives focus.
 */
void tui_form_add(tui_form *f, tui_widget *child);

/*
 * tui_form_config - Set margin and spacing, in cells.
 */
void tui_form_config(tui_form *f, int margin, int spacing);

#endif /* FLAVOR_FORM_H */
