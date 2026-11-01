#include "widget/form.h"
#include <stdlib.h>

/*
 * form_get_inner - Calculate the inner content area, respecting the border.
 */
static void form_get_inner(const flv_form *f, int *x, int *y, int *w, int *h) {
	flv_widget_state *state = flv_widget_get_state((flv_widget *)f);
	int bw = state->border.enabled ? 1 : 0;
	*x = f->base.rect.x + bw;
	*y = f->base.rect.y + bw;
	*w = f->base.rect.w - 2 * bw;
	*h = f->base.rect.h - 2 * bw;
}

static void on_scrollbar_change(void *user, int new_offset) {
	flv_form *f = (flv_form *)user;
	f->scroll_top = new_offset;
}

static void ensure_visible(flv_form *f) {
	if (f->focused_index < 0 || f->focused_index >= f->nchildren) return;

	int _, r_h;
	form_get_inner(f, &_, &_, &_, &r_h);

	int content_y = f->margin;
	int child_h = 0;

	for (int i = 0; i <= f->focused_index; i++) {
		child_h = f->children[i]->rect.h ? f->children[i]->rect.h : 3;
		if (i < f->focused_index) {
			content_y += child_h + f->spacing;
		}
	}

	if (content_y - f->scroll_top < f->margin) {
		f->scroll_top = content_y - f->margin;
	} else if (content_y + child_h - f->scroll_top > r_h - f->margin) {
		f->scroll_top = content_y + child_h - r_h + f->margin;
	}
	if (f->scroll_top < 0) f->scroll_top = 0;
}

static void form_draw(flv_widget *base, flv_canvas *c) {
	flv_form *f = (flv_form *)base;
	flv_rect r = f->base.rect;
	if (r.w <= 0 || r.h <= 0) return;

	flv_widget_state *state = flv_widget_get_state(base);

	/* 1. Fill background */
	flv_canvas_fill(c, r, ' ', state->bg);

	/* 2. Draw border */
	if (state->border.enabled && r.w > 2 && r.h > 2) {
		flv_canvas_put(c, r.x,           r.y,           state->border.tl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y,           state->border.tr, state->border_color);
		flv_canvas_put(c, r.x,           r.y + r.h - 1, state->border.bl, state->border_color);
		flv_canvas_put(c, r.x + r.w - 1, r.y + r.h - 1, state->border.br, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y,           r.w - 2, state->border.h, state->border_color);
		flv_canvas_hline(c, r.x + 1, r.y + r.h - 1, r.w - 2, state->border.h, state->border_color);
		flv_canvas_vline(c, r.x,           r.y + 1, r.h - 2, state->border.v, state->border_color);
		flv_canvas_vline(c, r.x + r.w - 1, r.y + 1, r.h - 2, state->border.v, state->border_color);
	}

	/* 3. Calculate inner area */
	int inner_x, inner_y, inner_w, inner_h;
	form_get_inner(f, &inner_x, &inner_y, &inner_w, &inner_h);
	if (inner_w <= 0 || inner_h <= 0) return;

	/* 4. Compute content height */
	int content_height = 0;
	for (int i = 0; i < f->nchildren; i++) {
		if (f->children[i]->rect.h == 0) f->children[i]->rect.h = 3;
		content_height += f->children[i]->rect.h + f->spacing;
	}
	content_height -= f->spacing;
	content_height += f->margin * 2;

	int has_bar = (content_height > inner_h);
	int content_w = inner_w - (f->margin * 2) - (has_bar ? 1 : 0);

	int y = inner_y + f->margin - f->scroll_top;

	/* 5. Place and draw children */
	for (int i = 0; i < f->nchildren; i++) {
		flv_widget *child = f->children[i];

		int child_w = child->rect.w;
		if (f->stretch_width) child_w = content_w;
		if (child_w > content_w) child_w = content_w;

		int child_x = inner_x + f->margin;
		if (!f->stretch_width) {
			if (f->align == FLV_ALIGN_CENTER)
				child_x = inner_x + f->margin + (content_w - child_w) / 2;
			else if (f->align == FLV_ALIGN_RIGHT)
				child_x = inner_x + f->margin + content_w - child_w;
		}

		child->rect.x = child_x;
		child->rect.w = child_w;
		child->rect.y = y;

		/* Draw if visible */
		if (child->rect.y + child->rect.h > inner_y + f->margin &&
			child->rect.y < inner_y + inner_h - f->margin) {
			flv_widget_draw(child, c);
			}
			y += child->rect.h + f->spacing;
	}

	/* 6. Draw scrollbar */
	if (has_bar) {
		f->scrollbar->base.rect = flv_rect_make(inner_x + inner_w - 1, inner_y, 1, inner_h);
		flv_scrollbar_set_state(f->scrollbar, content_height, inner_h, f->scroll_top);
		flv_widget_draw((flv_widget *)f->scrollbar, c);
	}
}

static int form_handle_key(flv_widget *base, int key) {
	flv_form *f = (flv_form *)base;
	if (f->nchildren == 0) return 0;

	if (key == '\t') {
		f->children[f->focused_index]->focused = 0;
		f->focused_index = (f->focused_index + 1) % f->nchildren;
		f->children[f->focused_index]->focused = 1;
		ensure_visible(f);
		return 1;
	}

	if (key == 0401) { /* Shift-Tab */
		f->children[f->focused_index]->focused = 0;
		f->focused_index = (f->focused_index - 1 + f->nchildren) % f->nchildren;
		f->children[f->focused_index]->focused = 1;
		ensure_visible(f);
		return 1;
	}

	/* Forward to focused child */
	if (flv_widget_handle_key(f->children[f->focused_index], key))
		return 1;

	/* Scroll */
	int _, r_h;
	form_get_inner(f, &_, &_, &_, &r_h);

	int content_height = 0;
	for (int i = 0; i < f->nchildren; i++)
		content_height += f->children[i]->rect.h + f->spacing;
	content_height -= f->spacing;
	content_height += f->margin * 2;

	int max_top = content_height - r_h;
	if (max_top < 0) max_top = 0;

	if (key == 0403) { if (f->scroll_top > 0) f->scroll_top--; return 1; }
	if (key == 0402) { if (f->scroll_top < max_top) f->scroll_top++; return 1; }
	if (key == 0523) { f->scroll_top -= r_h; if (f->scroll_top < 0) f->scroll_top = 0; return 1; }
	if (key == 0522) { f->scroll_top += r_h; if (f->scroll_top > max_top) f->scroll_top = max_top; return 1; }
	if (key == 0406) { f->scroll_top = 0; return 1; }
	if (key == 0550) { f->scroll_top = max_top; return 1; }

	return 0;
}

static int form_handle_mouse(flv_widget *base, flv_mouse_event ev, int x, int y) {
	flv_form *f = (flv_form *)base;
	int redraw = 0;

	/* Hover tracking for the form itself */
	if (ev == FLV_MOUSE_EVENT_MOVE) {
		int old = base->hovered;
		base->hovered = flv_rect_contains(base->rect, x, y);
		if (old != base->hovered) redraw = 1;
	}

	/* Scrollbar */
	int _, r_h;
	form_get_inner(f, &_, &_, &_, &r_h);
	int content_height = 0;
	for (int i = 0; i < f->nchildren; i++)
		content_height += f->children[i]->rect.h + f->spacing;
	content_height -= f->spacing;
	content_height += f->margin * 2;

	if (content_height > r_h) {
		if (flv_widget_handle_mouse((flv_widget *)f->scrollbar, ev, x, y))
			redraw = 1;
	}

	if (ev == FLV_MOUSE_EVENT_CLICK) {
		for (int i = 0; i < f->nchildren; i++) {
			if (flv_rect_contains(f->children[i]->rect, x, y)) {
				if (f->focused_index != i) {
					if (f->focused_index >= 0 && f->focused_index < f->nchildren)
						f->children[f->focused_index]->focused = 0;
					f->focused_index = i;
					f->children[i]->focused = 1;
				}
				break;
			}
		}
	}

	for (int i = 0; i < f->nchildren; i++) {
		if (flv_widget_handle_mouse(f->children[i], ev, x, y))
			redraw = 1;
	}
	return redraw;
}

static void form_destroy(flv_widget *base) {
	flv_form *f = (flv_form *)base;
	flv_widget_destroy((flv_widget *)f->scrollbar);
	free(f->children);
	free(f);
}

flv_form *flv_form_new(void) {
	flv_form *f = calloc(1, sizeof(*f));
	if (!f) return NULL;

	f->base.vt.draw         = form_draw;
	f->base.vt.handle_key   = form_handle_key;
	f->base.vt.handle_mouse = form_handle_mouse;
	f->base.vt.destroy      = form_destroy;

	f->margin        = 1;
	f->spacing       = 1;
	f->stretch_width = 1;
	f->align         = FLV_ALIGN_LEFT;
	f->scrollbar     = flv_scrollbar_new(FLV_SCROLLBAR_VERTICAL, on_scrollbar_change, f);

	/* Default theme: no border, transparent bg */
	f->base.theme.normal.border  = flv_border_none();
	f->base.theme.normal.bg      = flv_style_default();
	f->base.theme.hover.border   = flv_border_none();
	f->base.theme.hover.bg       = flv_style_default();
	f->base.theme.focused.border = flv_border_none();
	f->base.theme.focused.bg     = flv_style_default();

	return f;
}

void flv_form_add(flv_form *f, flv_widget *child) {
	if (!f || !child) return;

	if (f->nchildren >= f->cap) {
		f->cap = f->cap ? f->cap * 2 : 8;
		f->children = realloc(f->children, f->cap * sizeof(flv_widget *));
	}
	if (f->nchildren == 0) child->focused = 1;
	f->children[f->nchildren++] = child;
}

void flv_form_config(flv_form *f, int margin, int spacing) {
	if (!f) return;
	f->margin  = margin;
	f->spacing = spacing;
}

void flv_form_set_stretch(flv_form *f, int stretch_width, flv_align align) {
	if (!f) return;
	f->stretch_width = stretch_width;
	f->align         = align;
}
