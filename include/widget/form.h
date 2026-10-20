#ifndef FLAVOR_FORM_H
#define FLAVOR_FORM_H

#include "widget.h"

typedef struct tui_form {
	tui_widget   base;
	tui_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;
	int          margin;
	int          spacing;
} tui_form;

tui_form *tui_form_new(void);
void tui_form_add(tui_form *f, tui_widget *child);
void tui_form_config(tui_form *f, int margin, int spacing);

#endif
