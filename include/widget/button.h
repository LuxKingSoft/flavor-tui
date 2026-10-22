#ifndef FLAVOR_BUTTON_H
#define FLAVOR_BUTTON_H

#include "widget.h"
#include "border.h"

/*
 * widget/button.h - Interactive push button.
 *
 * A button draws a label (centered by default), an optional border,
 * and three visual states: normal, hover (focused or mouse over),
 * and pressed (mouse held down).
 *
 * Activation:
 *   - Keyboard: Enter, Space. Requires focus.
 *   - Mouse: PRESS inside sets the pressed state; RELEASE inside
 *     triggers on_click. Releasing outside cancels the press, which
 *     is the standard "slide off to cancel" behavior.
 *
 * Styling:
 *   Each state has its own flv_style. By default, only BOLD on hover
 *   and an inverted pair on press; override via flv_button_set_styles()
 *   for anything more elaborate (e.g., colored primary buttons).
 *
 *   Border is optional. Use flv_border_none() for a flat button.
 */

typedef void (*flv_button_cb)(void *user);

typedef struct flv_button {
	flv_widget base;
	char      *label;           /* owned */

	flv_style  style_normal;
	flv_style  style_hover;
	flv_style  style_pressed;

	flv_border_style border;
	flv_style  border_style;

	int        is_pressing;     /* 1 while the mouse is held down */

	flv_button_cb on_click;
	void         *on_click_user;
} flv_button;

/*
 * flv_button_new - Allocate a button with the given label.
 * The label is copied; the caller may free the original.
 * Returns NULL on OOM.
 */
flv_button *flv_button_new(const char *label, flv_button_cb cb,
						   void *user);

/*
 * flv_button_set_size - Explicit width and height in cells.
 * Ignored by layout containers that override size themselves.
 */
void flv_button_set_size(flv_button *b, int w, int h);

/*
 * flv_button_set_styles - Configure the three visual states.
 * Pass flv_style_default() for any state to inherit the terminal's
 * defaults (usually not what you want for hover/press, but valid).
 */
void flv_button_set_styles(flv_button *b, flv_style normal,
						   flv_style hover, flv_style pressed);

/*
 * flv_button_set_border - Configure the border and its color.
 * Use flv_border_none() to remove the frame entirely.
 */
void flv_button_set_border(flv_button *b, flv_border_style border,
						   flv_style border_style);

#endif /* FLAVOR_BUTTON_H */
