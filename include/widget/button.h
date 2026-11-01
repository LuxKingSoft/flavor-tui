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
 *     triggers on_click. Releasing outside cancels the press, which
 *     is the standard "slide off to cancel" behavior.
 *
 * Styling:
 *   The button uses the universal widget theme (base.theme) for its
 *   normal, hover, and focused states (borders, colors, backgrounds).
 *   The "pressed" state is button-specific and stored locally.
 *   Configure the theme directly via btn->base.theme.
 */

typedef void (*flv_button_cb)(void *user);

typedef struct flv_button {
	flv_widget base;
	char      *label;           /* owned */

	flv_style  style_pressed;   /* Local style for when mouse is down */
	int        is_pressing;     /* 1 while the mouse is held down */

	flv_button_cb on_click;
	void         *on_click_user;
} flv_button;

/*
 * flv_button_new - Allocate a button with the given label.
 * The label is copied; the caller may free the original.
 * Returns NULL on OOM.
 */
flv_button *flv_button_new(const char *label, flv_button_cb cb, void *user);

/*
 * flv_button_set_size - Explicit width and height in cells.
 * Ignored by layout containers that override size themselves.
 */
void flv_button_set_size(flv_button *b, int w, int h);

#endif /* FLAVOR_BUTTON_H */
