#ifndef FLAVOR_BUTTON_H
#define FLAVOR_BUTTON_H

#include "widget.h"
#include "border.h"

/*
 * widget/button.h - Interactive push button.
 *
 * A button draws a label (centered by default), an optional border,
 * and visual states: normal, hover (focused or mouse over), and
 * pressed (mouse held down).
 *
 * Activation:
 *   - Keyboard: Enter, Space. Requires focus.
 *   - Mouse: PRESS inside sets the pressed state; RELEASE inside
 *            clears it; CLICK fires `base.on_click`.
 *   - Slide off to cancel: releasing outside the button cancels
 *     the click (CLICK is not delivered because the pointer is not
 *     inside the rect).
 *
 * Events:
 *   The button does not define its own click callback. It uses the
 *   generic widget event `base.on_click` / `base.on_click_user`
 *   (flv_widget_event_fn), the same one every widget exposes. That
 *   keeps a single callback model across the toolkit and lets a
 *   button be re-bound at runtime like any other widget:
 *
 *     btn->base.on_click      = my_handler;
 *     btn->base.on_click_user = my_context;
 *
 *   The callback is invoked with `self` = the flv_widget* of the
 *   button, so callers cast it back to flv_button* if they need
 *   label-specific data.
 *
 * Styling:
 *   The button uses the universal widget theme (base.theme) for its
 *   normal, hover, and focused states (borders, colors, backgrounds).
 *   The "pressed" state is button-specific and stored locally.
 *   Configure the theme directly via btn->base.theme.
 */

typedef struct flv_button {
	flv_widget base;
	char      *label;           /* owned */

	flv_style  style_pressed;   /* Local style for when mouse is down */
	int        is_pressing;     /* 1 while the mouse is held down */
} flv_button;

/*
 * flv_button_new - Allocate a button with the given label.
 * The label is copied; the caller may free the original.
 *
 * `on_click` and `user` are stored in base.on_click and
 * base.on_click_user respectively. Either may be NULL.
 *
 * Returns NULL on OOM.
 */
flv_button *flv_button_new(const char *label,
						   flv_widget_event_fn on_click,
						   void *user);

/*
 * flv_button_set_size - Explicit width and height in cells.
 * Ignored by layout containers that override size themselves.
 */
void flv_button_set_size(flv_button *b, int w, int h);

#endif /* FLAVOR_BUTTON_H */
