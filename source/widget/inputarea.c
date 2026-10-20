#include "widget/border.h"
#include "widget/inputarea.h"
#include <stdlib.h>
#include <string.h>

static void input_draw(tui_widget *base, tui_canvas *c) {
	tui_inputarea *ia = (tui_inputarea *)base;
	tui_rect r = ia->base.rect;

	tui_style s = ia->base.focused ? ia->style_focused : ia->style_normal;

	/* Fondo */
	tui_canvas_fill(c, r, ' ', s);

	/* Borde simple si se desea */
	// if (ia->border.enabled) { ... }

	/* Dibujar texto con scroll horizontal */
	int draw_x = r.x + 1;
	int max_w = r.w - 2;
	int start_idx = ia->scroll_x;

	for (int i = 0; i < max_w && start_idx + i < ia->len; i++) {
		tui_canvas_put(c, draw_x + i, r.y + (r.h / 2), ia->buffer[start_idx + i], s);
	}

	/* Cursor parpadeante (solo si tiene el foco) */
	if (ia->base.focused) {
		int cursor_x = draw_x + (ia->cursor_pos - ia->scroll_x);
		if (cursor_x >= draw_x && cursor_x < draw_x + max_w) {
			tui_canvas_put(c, cursor_x, r.y + (r.h / 2), '_', s);
		}
	}
}

static int input_handle_key(tui_widget *base, int key) {
	tui_inputarea *ia = (tui_inputarea *)base;
	if (!ia->base.focused) return 0;

	if (key == 0403 || key == 0402) { /* Flechas arriba/abajo: ignorar en input de 1 línea */
		return 0;
	}
	if (key == 0404 || key == 0405) { /* Flechas izq/der */
		if (key == 0404 && ia->cursor_pos > 0) ia->cursor_pos--;
		if (key == 0405 && ia->cursor_pos < ia->len) ia->cursor_pos++;

		/* Ajustar scroll horizontal */
		if (ia->cursor_pos < ia->scroll_x) ia->scroll_x = ia->cursor_pos;
		if (ia->cursor_pos >= ia->scroll_x + ia->base.rect.w - 2) ia->scroll_x = ia->cursor_pos - ia->base.rect.w + 3;
		return 1;
	}

	if (key == 0407 || key == 0177) { /* Backspace */
		if (ia->cursor_pos > 0) {
			memmove(&ia->buffer[ia->cursor_pos - 1], &ia->buffer[ia->cursor_pos], ia->len - ia->cursor_pos + 1);
			ia->cursor_pos--;
			ia->len--;
			return 1;
		}
	}

	/* Caracteres imprimibles */
	if (key >= 32 && key <= 126) {
		if (ia->len + 1 >= ia->cap) {
			ia->cap = ia->cap ? ia->cap * 2 : 64;
			ia->buffer = realloc(ia->buffer, ia->cap);
		}
		memmove(&ia->buffer[ia->cursor_pos + 1], &ia->buffer[ia->cursor_pos], ia->len - ia->cursor_pos + 1);
		ia->buffer[ia->cursor_pos] = (char)key;
		ia->cursor_pos++;
		ia->len++;

		if (ia->cursor_pos >= ia->scroll_x + ia->base.rect.w - 2)
			ia->scroll_x = ia->cursor_pos - ia->base.rect.w + 3;
		return 1;
	}
	return 0;
}

static int input_handle_mouse(tui_widget *base, tui_mouse_event ev, int x, int y) {
	tui_inputarea *ia = (tui_inputarea *)base;

	if (ev == TUI_MOUSE_EVENT_CLICK && tui_rect_contains(ia->base.rect, x, y)) {
		/* Posicionar el cursor aproximado donde se hizo clic */
		int rel_x = x - (ia->base.rect.x + 1); /* +1 por el margen interno */
		int new_pos = ia->scroll_x + rel_x;
		if (new_pos < 0) new_pos = 0;
		if (new_pos > ia->len) new_pos = ia->len;

		ia->cursor_pos = new_pos;
		return 1;
	}
	return 0;
}

static void input_destroy(tui_widget *base) {
	tui_inputarea *ia = (tui_inputarea *)base;
	free(ia->buffer);
	free(ia);
}

tui_inputarea *tui_inputarea_new(int width) {
	tui_inputarea *ia = calloc(1, sizeof(*ia));
	ia->base.vt.draw = input_draw;
	ia->base.vt.handle_key = input_handle_key;
	ia->base.vt.handle_mouse = input_handle_mouse;
	ia->base.vt.destroy = input_destroy;
	ia->cap = 64;
	ia->buffer = calloc(1, ia->cap);
	ia->style_normal = tui_style_make(TUI_COLOR_DEFAULT, TUI_COLOR_DEFAULT, 0);
	ia->style_focused = tui_style_make(TUI_COLOR_DEFAULT, TUI_COLOR_DEFAULT, TUI_ATTR_REVERSE);
	ia->base.rect = tui_rect_make(0, 0, width, 1);
	return ia;
}

void tui_inputarea_set_text(tui_inputarea *ia, const char *text) {
	if (!ia || !text) return;
	size_t n = strlen(text);
	if (n + 1 > ia->cap) {
		ia->cap = n + 1;
		ia->buffer = realloc(ia->buffer, ia->cap);
	}
	memcpy(ia->buffer, text, n + 1);
	ia->len = n;
	ia->cursor_pos = n;
}

const char *tui_inputarea_get_text(const tui_inputarea *ia) {
	return ia ? ia->buffer : NULL;
}
