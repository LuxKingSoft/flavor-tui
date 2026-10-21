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
 *   Each state has its own tui_style. By default, only BOLD on hover
 *   and an inverted pair on press; override via tui_button_set_styles()
 *   for anything more elaborate (e.g., colored primary buttons).
 *
 *   Border is optional. Use tui_border_none() for a flat button.
 */

typedef void (*tui_button_cb)(void *user);

typedef struct tui_button {
	tui_widget base;
	char      *label;           /* owned */

	tui_style  style_normal;
	tui_style  style_hover;
	tui_style  style_pressed;

	tui_border_style border;
	tui_style  border_style;

	int        is_pressing;     /* 1 while the mouse is held down */

	tui_button_cb on_click;
	void         *on_click_user;
} tui_button;

/*
 * tui_button_new - Allocate a button with the given label.
 * The label is copied; the caller may free the original.
 * Returns NULL on OOM.
 */
tui_button *tui_button_new(const char *label, tui_button_cb cb,
						   void *user);

/*
 * tui_button_set_size - Explicit width and height in cells.
 * Ignored by layout containers that override size themselves.
 */
void tui_button_set_size(tui_button *b, int w, int h);

/*
 * tui_button_set_styles - Configure the three visual states.
 * Pass tui_style_default() for any state to inherit the terminal's
 * defaults (usually not what you want for hover/press, but valid).
 */
void tui_button_set_styles(tui_button *b, tui_style normal,
						   tui_style hover, tui_style pressed);

/*
 * tui_button_set_border - Configure the border and its color.
 * Use tui_border_none() to remove the frame entirely.
 */
void tui_button_set_border(tui_button *b, tui_border_style border,
						   tui_style border_style);

#endif /* FLAVOR_BUTTON_H */
