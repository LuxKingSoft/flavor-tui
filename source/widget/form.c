#include "widget/form.h"
#include <stdlib.h>

/*
 * on_scrollbar_change - Callback invoked by the scrollbar.
 * Updates the form's scroll position.
 */
static void on_scrollbar_change(void *user, int new_offset)
{
	flv_form *f = (flv_form *)user;
	f->scroll_top = new_offset;
}

/*
 * ensure_visible - Adjust scroll_top so the focused child is visible.
 */
static void ensure_visible(flv_form *f)
{
	if (f->focused_index < 0 || f->focused_index >= f->nchildren) return;

	int r_h = f->base.rect.h;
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

static void form_draw(flv_widget *base, flv_canvas *c)
{
	flv_form *f = (flv_form *)base;
	flv_rect r = f->base.rect;
	if (r.w <= 0 || r.h <= 0) return;

	/* Calculate total content height */
	int content_height = 0;
	for (int i = 0; i < f->nchildren; i++) {
		if (f->children[i]->rect.h == 0) f->children[i]->rect.h = 3;
		content_height += f->children[i]->rect.h + f->spacing;
	}
	content_height -= f->spacing;
	content_height += f->margin * 2;

	int has_bar = (content_height > r.h);
	int content_w = r.w - (f->margin * 2) - (has_bar ? 1 : 0);

	int y = r.y + f->margin - f->scroll_top;

	for (int i = 0; i < f->nchildren; i++) {
		flv_widget *child = f->children[i];

		/* Determine Width */
		int child_w = child->rect.w;
		if (f->stretch_width) {
			child_w = content_w;
		}

		/* Determine X Position */
		int child_x = r.x + f->margin;
		if (!f->stretch_width) {
			if (f->align == FLV_ALIGN_CENTER) {
				child_x = r.x + f->margin + (content_w - child_w) / 2;
			} else if (f->align == FLV_ALIGN_RIGHT) {
				child_x = r.x + f->margin + content_w - child_w;
			}
		}

		child->rect.x = child_x;
		child->rect.w = child_w;
		child->rect.y = y;

		/* Draw if visible */
		if (child->rect.y + child->rect.h > r.y + f->margin &&
			child->rect.y < r.y + r.h - f->margin) {
			flv_widget_draw(child, c);
			}
			y += child->rect.h + f->spacing;
	}

	if (has_bar) {
		f->scrollbar->base.rect = flv_rect_make(r.x + r.w - 1, r.y, 1, r.h);
		flv_scrollbar_set_state(f->scrollbar, content_height, r.h, f->scroll_top);
		flv_widget_draw((flv_widget *)f->scrollbar, c);
	}
}

static int form_handle_key(flv_widget *base, int key)
{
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
	if (flv_widget_handle_key(f->children[f->focused_index], key)) {
		return 1;
	}

	/* Scroll if child didn't handle it */
	int r_h = f->base.rect.h;
	int content_height = 0;
	for (int i = 0; i < f->nchildren; i++) {
		content_height += f->children[i]->rect.h + f->spacing;
	}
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

static int form_handle_mouse(flv_widget *base, flv_mouse_event ev,
							 int x, int y)
{
	flv_form *f = (flv_form *)base;

	/* Scrollbar has priority */
	int content_height = 0;
	for (int i = 0; i < f->nchildren; i++) {
		content_height += f->children[i]->rect.h + f->spacing;
	}
	content_height -= f->spacing;
	content_height += f->margin * 2;

	if (content_height > f->base.rect.h) {
		if (flv_widget_handle_mouse((flv_widget *)f->scrollbar, ev, x, y))
			return 1;
	}

	if (ev == FLV_MOUSE_EVENT_CLICK) {
		for (int i = 0; i < f->nchildren; i++) {
			if (flv_rect_contains(f->children[i]->rect, x, y)) {
				if (f->focused_index != i) {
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
			return 1;
	}
	return 0;
}

static void form_destroy(flv_widget *base)
{
	flv_form *f = (flv_form *)base;
	flv_widget_destroy((flv_widget *)f->scrollbar);
	free(f->children);
	free(f);
}

flv_form *flv_form_new(void)
{
	flv_form *f = calloc(1, sizeof(*f));
	if (!f) return NULL;

	f->base.vt.draw         = form_draw;
	f->base.vt.handle_key   = form_handle_key;
	f->base.vt.handle_mouse = form_handle_mouse;
	f->base.vt.destroy      = form_destroy;

	f->margin  = 1;
	f->spacing = 1;
	f->stretch_width = 1;               /* Default: stretch */
	f->align         = FLV_ALIGN_LEFT;  /*Default: left */
	f->scrollbar = flv_scrollbar_new(FLV_SCROLLBAR_VERTICAL, on_scrollbar_change, f);
	return f;
}

void flv_form_add(flv_form *f, flv_widget *child)
{
	if (!f || !child) return;

	if (f->nchildren >= f->cap) {
		f->cap = f->cap ? f->cap * 2 : 8;
		f->children = realloc(f->children, f->cap * sizeof(flv_widget *));
	}
	if (f->nchildren == 0) child->focused = 1;
	f->children[f->nchildren++] = child;
}

void flv_form_config(flv_form *f, int margin, int spacing)
{
	if (!f) return;
	f->margin  = margin;
	f->spacing = spacing;
}

void flv_form_set_stretch(flv_form *f, int stretch_width, flv_align align)
{
	if (!f) return;
	f->stretch_width = stretch_width;
	f->align = align;
}
