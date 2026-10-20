#ifndef FLAVOR_BUTTON_H
#define FLAVOR_BUTTON_H

#include "widget.h"
#include "border.h"

typedef void (*tui_button_cb)(void *user);

typedef struct tui_button {
	tui_widget base;
	char      *label;

	tui_style  style_normal;
	tui_style  style_hover;
	tui_style  style_pressed;

	tui_border_style border;
	tui_style  border_style;

	int        is_pressing;

	tui_button_cb on_click;
	void         *on_click_user;
} tui_button;

tui_button *tui_button_new(const char *label, tui_button_cb cb, void *user);
void tui_button_set_size(tui_button *b, int w, int h);
void tui_button_set_styles(tui_button *b, tui_style normal, tui_style hover, tui_style pressed);
void tui_button_set_border(tui_button *b, tui_border_style border, tui_style border_style);

#endif
