#ifndef FLAVOR_BUTTON_H
#define FLAVOR_BUTTON_H

#include "widget.h"
#include "border.h"

/*
 * widget/button.h - Interactive push button.
 *
 * A button draws a label, an optional border, and visual states
 * (normal, hover, focused, pressed, disabled) defined by base.theme.
 *
 * To make a button temporarily non-interactive, use
 * flv_widget_set_enabled((flv_widget *)btn, 0). The button then
 * renders with theme.disabled and does not fire on_click. To keep
 * the button interactive but apply a custom "busy" look, override
 * the theme states directly; the widget treats them as opaque
 * styles.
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
 *   normal, hover, focused, pressed, and disabled states (borders,
 *   colors, backgrounds). All five states live in base.theme and are
 *   shared with every other widget; the button is simply the only
 *   built-in widget that gives theme.active a distinct default
 *   (bright "button press" look). Configure directly via
 *   btn->base.theme, or set theme.active = theme.normal to suppress
 *   the pressed flash entirely.
 */

#include <stdint.h>

typedef struct {
	flv_widget base;
	char      *label;           /* owned */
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

/*
 * flv_button_set_label - Replace the button label.
 *
 * The string is copied; the caller keeps ownership of the original.
 * Useful for the busy state ("Login" -> "Logging..." -> "Login").
 */
void flv_button_set_label(flv_button *b, const char *label);

#endif /* FLAVOR_BUTTON_H */
