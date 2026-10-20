#include "widget/form.h"
#include <stdlib.h>

static void form_draw(tui_widget *base, tui_canvas *c) {
	tui_form *f = (tui_form *)base;
	tui_rect r = f->base.rect;
	if (r.w <= 0 || r.h <= 0) return;

	int y = r.y + f->margin;

	/* Formulario apilado verticalmente */
	for (int i = 0; i < f->nchildren; i++) {
		tui_widget *child = f->children[i];

		/* Ajustar el ancho al del formulario, respetando margen */
		child->rect.x = r.x + f->margin;
		child->rect.w = r.w - (f->margin * 2);
		child->rect.y = y;

		/* Si el hijo no tiene altura explícita, usar 3 por defecto */
		if (child->rect.h == 0) child->rect.h = 3;

		tui_widget_draw(child, c);
		y += child->rect.h + f->spacing;
	}
}

static int form_handle_key(tui_widget *base, int key) {
	tui_form *f = (tui_form *)base;
	if (f->nchildren == 0) return 0;

	if (key == '\t') {
		f->children[f->focused_index]->focused = 0;
		f->focused_index = (f->focused_index + 1) % f->nchildren;
		f->children[f->focused_index]->focused = 1;
		return 1;
	}

	if (key == 0401) { /* Shift+Tab (KEY_BTAB) */
		f->children[f->focused_index]->focused = 0;
		f->focused_index = (f->focused_index - 1 + f->nchildren) % f->nchildren;
		f->children[f->focused_index]->focused = 1;
		return 1;
	}

	return tui_widget_handle_key(f->children[f->focused_index], key);
}

static int form_handle_mouse(tui_widget *base, tui_mouse_event ev, int x, int y) {
	tui_form *f = (tui_form *)base;

	/* Dar foco al hijo clickeado */
	if (ev == TUI_MOUSE_EVENT_CLICK) {
		for (int i = 0; i < f->nchildren; i++) {
			if (tui_rect_contains(f->children[i]->rect, x, y)) {
				if (f->focused_index != i) {
					f->children[f->focused_index]->focused = 0;
					f->focused_index = i;
					f->children[i]->focused = 1;
				}
			}
		}
	}

	for (int i = 0; i < f->nchildren; i++) {
		if (tui_widget_handle_mouse(f->children[i], ev, x, y))
			return 1;
	}
	return 0;
}

static void form_destroy(tui_widget *base) {
	tui_form *f = (tui_form *)base;
	free(f->children);
	free(f);
}

tui_form *tui_form_new(void) {
	tui_form *f = calloc(1, sizeof(*f));
	f->base.vt.draw = form_draw;
	f->base.vt.handle_key = form_handle_key;
	f->base.vt.handle_mouse = form_handle_mouse;
	f->base.vt.destroy = form_destroy;
	f->margin = 1;
	f->spacing = 1;
	return f;
}

void tui_form_add(tui_form *f, tui_widget *child) {
	if (!f || !child) return;
	if (f->nchildren >= f->cap) {
		f->cap = f->cap ? f->cap * 2 : 8;
		f->children = realloc(f->children, f->cap * sizeof(tui_widget *));
	}
	if (f->nchildren == 0) child->focused = 1;
	f->children[f->nchildren++] = child;
}

void tui_form_config(tui_form *f, int margin, int spacing) {
	if (!f) return;
	f->margin = margin;
	f->spacing = spacing;
}
