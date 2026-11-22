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

/*
 * flv_form_focus_fn - Callback fired when the focused child changes.
 *
 *   f     : the form
 *   index : new focused index, or -1 if none
 *   child : the focused child, or NULL if index == -1
 *   user  : context registered with flv_form_set_on_focus_change()
 */
typedef struct flv_form flv_form;

typedef void (*flv_form_focus_fn)(flv_form *f, int index,
								  flv_widget *child, void *user);

struct flv_form {
	flv_widget   base;
	flv_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;

	int          child_margin;    /* default margin for children (all sides)  */
	int          spacing;         /* gap between children         */

	int            scroll_top;
	flv_scrollbar *scrollbar;

	/* --- Focus callback and wrap policy ------------------------- */
	flv_form_focus_fn on_focus_change;
	void             *on_focus_change_user;
	int               wrap_focus;   /* default 0 */

	/* --- Layout configuration ------------------------------------ */
	int            stretch_width; /* default 1 */
};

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

/* --- Focus control ---------------------------------------------- */

/*
 * flv_form_focus - Move focus to the child at `index`.
 *
 * index == -1 clears focus (no child focused).
 * Does NOT require child->tab_stop; programmatic focus bypasses the
 * Tab-navigation filter on purpose (a caller focusing a read-only
 * status field is legitimate).
 *
 * Calls ensure_visible() so the new child is scrolled into view, and
 * fires on_focus_change.
 *
 * Returns FLV_INVALID_ARG if f is NULL or index is out of range.
 */
flv_error flv_form_focus(flv_form *f, int index);

/*
 * flv_form_get_focused - Return the focused child index, or -1.
 *
 * Robust against external flv_widget_set_focused() calls: if
 * f->focused_index points to a child whose focused flag was cleared
 * behind our back, the function recomputes and returns the child
 * that actually has focused == 1, or -1.
 */
int flv_form_get_focused(const flv_form *f);

/*
 * flv_form_focus_next / flv_form_focus_prev - Step focus by one
 * tab-stoppable child.
 *
 * Honors tab_stop and enabled. If wrap_focus is enabled (see
 * flv_form_set_wrap_focus) the step wraps within the form; otherwise
 * it returns FLV_END at the boundary and the parent container is
 * expected to handle the transition.
 */
flv_error flv_form_focus_next(flv_form *f);
flv_error flv_form_focus_prev(flv_form *f);

/*
 * flv_form_set_wrap_focus - Enable wrap-around inside the form.
 *
 *   0 (default): Tab on the last child returns FLV_END; the parent
 *                window is expected to wrap.
 *   1          : Tab on the last child jumps back to the first one.
 *
 * Use 1 when the form is the root container (no parent window).
 */
void flv_form_set_wrap_focus(flv_form *f, int wrap);

/*
 * flv_form_set_on_focus_change - Register a focus-change callback.
 *
 * Passing NULL removes it. Fired by:
 *   - flv_form_focus()
 *   - form_handle_key() on Tab / Shift-Tab
 *   - form_handle_mouse() on click-to-focus
 *   - flv_form_remove_child() / flv_form_clear()
 *   - form_focus_first() / form_focus_last()
 */
void flv_form_set_on_focus_change(flv_form *f,
								  flv_form_focus_fn cb, void *user);

/* --- Dynamic children ------------------------------------------- */

/*
 * flv_form_remove_child - Remove `child` from the form.
 *
 * Clears the child's focus flag if it was focused (does NOT destroy it:
 * the caller still owns every widget).
 *
 * Returns:
 *   FLV_OK          removed
 *   FLV_INVALID_ARG f or child is NULL, or child is not in the form
 */
flv_error flv_form_remove_child(flv_form *f, flv_widget *child);

/*
 * flv_form_clear - Remove every child.
 *
 * Clears focus on the focused child, resets scroll_top, and fires
 * on_focus_change with index == -1. Does NOT destroy the children.
 */
void flv_form_clear(flv_form *f);

/*
 * flv_validity_scope - What subset of the form gets the validity update.
 */
typedef enum {
	FLV_VALIDITY_SELF = 0,   /* the form widget itself               */
	FLV_VALIDITY_ALL,        /* every descendant (recursive)         */
	FLV_VALIDITY_BY_TYPE,    /* every descendant of a given type     */
	FLV_VALIDITY_ONE         /* exactly one child (`widget` arg)     */
} flv_validity_scope;

/*
 * flv_form_set_validity - Apply a validity state to one or more widgets.
 *
 * Scope determines the target set:
 *   FLV_VALIDITY_SELF      : only the form's base widget.
 *                            Useful for "the form as a whole is
 *                            invalid" banners.
 *   FLV_VALIDITY_ALL       : every descendant (recursive), including
 *                            nested containers and their leaves.
 *   FLV_VALIDITY_BY_TYPE   : every descendant whose type matches
 *                            `type` (e.g. all textboxes). `type`
 *                            may be FLV_WIDGET_TYPE_ANY to mean "all
 *                            non-container widgets" (skip forms/
 *                            layouts/windows).
 *   FLV_VALIDITY_ONE       : exactly `widget`. It does not need to
 *                            be a direct child; any descendant is
 *                            accepted. Pass NULL for SELF or OTHER
 *                            scopes.
 *
 * `severity` and `message` are forwarded to flv_widget_set_validity()
 * on each match. Pass FLV_VALID_NONE + NULL to clear.
 *
 * Returns:
 *   FLV_OK          applied
 *   FLV_INVALID_ARG f is NULL, or scope is ONE and widget is NULL,
 *                   or scope is BY_TYPE and type is UNKNOWN
 *   FLV_NO_MEMORY   internal query failed (OOM)
 *
 * Note: `type` is ignored for scopes other than FLV_VALIDITY_BY_TYPE;
 * `widget` is ignored for scopes other than FLV_VALIDITY_ONE.
 */
flv_error flv_form_set_validity(flv_form *f, flv_validity_scope scope,
								flv_widget_type type, flv_widget *widget,
								flv_validity severity, const char *message);

#endif /* FLAVOR_FORM_H */
