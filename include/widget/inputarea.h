#ifndef FLAVOR_INPUTAREA_H
#define FLAVOR_INPUTAREA_H

#include "border.h"
#include "widget.h"

typedef struct tui_inputarea {
	tui_widget base;
	char      *buffer;
	int        len;
	int        cap;
	int        cursor_pos;
	int        scroll_x; /* Para cuando el texto es más largo que el área */

	tui_style  style_normal;
	tui_style  style_focused;
	tui_border_style border;
} tui_inputarea;

tui_inputarea *tui_inputarea_new(int width);
void tui_inputarea_set_text(tui_inputarea *ia, const char *text);
const char *tui_inputarea_get_text(const tui_inputarea *ia);

#endif
