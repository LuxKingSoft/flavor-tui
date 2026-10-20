#include "widget/scrollbar.h"
#include <stdlib.h>

#define CHAR_UP   0x25B2 /* ▲ */
#define CHAR_DOWN 0x25BC /* ▼ */
#define CHAR_LEFT 0x25C0 /* ◀ */
#define CHAR_RIGHT 0x25B6 /* ▶ */
#define CHAR_TRACK_V 0x2502 /* │ */
#define CHAR_TRACK_H 0x2500 /* ─ */
#define CHAR_THUMB_V 0x2588 /* █ */
#define CHAR_THUMB_H 0x2501 /* ━ */

static void get_thumb_rect(const tui_scrollbar *sb, tui_rect *out_rect, int *out_track_start, int *out_track_len) {
	tui_rect r = sb->base.rect;
	int max_offset = sb->total - sb->visible;
	if (max_offset < 1) max_offset = 1;

	if (sb->orientation == TUI_SCROLLBAR_VERTICAL) {
		int track_len = r.h - 2;
		if (track_len < 1) track_len = 1;
		int thumb_h = (track_len * sb->visible) / sb->total;
		if (thumb_h < 1) thumb_h = 1;

		int thumb_y = r.y + 1 + (sb->offset * (track_len - thumb_h)) / max_offset;

		*out_track_start = r.y + 1;
		*out_track_len = track_len;
		*out_rect = tui_rect_make(r.x, thumb_y, 1, thumb_h);
	} else {
		int track_len = r.w - 2;
		if (track_len < 1) track_len = 1;
		int thumb_w = (track_len * sb->visible) / sb->total;
		if (thumb_w < 1) thumb_w = 1;

		int thumb_x = r.x + 1 + (sb->offset * (track_len - thumb_w)) / max_offset;

		*out_track_start = r.x + 1;
		*out_track_len = track_len;
		*out_rect = tui_rect_make(thumb_x, r.y, thumb_w, 1);
	}
}

static void scrollbar_draw(tui_widget *base, tui_canvas *c) {
	tui_scrollbar *sb = (tui_scrollbar *)base;
	tui_rect r = sb->base.rect;
	if (r.w <= 0 || r.h <= 0) return;
	if (sb->total <= sb->visible) return; /* No hace falta scrollbar */

		tui_rect thumb_r;
	int track_start, track_len;
	get_thumb_rect(sb, &thumb_r, &track_start, &track_len);

	if (sb->orientation == TUI_SCROLLBAR_VERTICAL) {
		/* Flechas */
		tui_canvas_put(c, r.x, r.y, CHAR_UP, sb->hover_part == 1 ? sb->btn_hover_style : sb->btn_style);
		tui_canvas_put(c, r.x, r.y + r.h - 1, CHAR_DOWN, sb->hover_part == 2 ? sb->btn_hover_style : sb->btn_style);
		/* Pista */
		tui_canvas_vline(c, r.x, track_start, track_len, CHAR_TRACK_V, sb->track_style);
		/* Pulgar */
		tui_canvas_vline(c, thumb_r.x, thumb_r.y, thumb_r.h, CHAR_THUMB_V, sb->thumb_style);
	} else {
		/* Horizontal */
		tui_canvas_put(c, r.x, r.y, CHAR_LEFT, sb->hover_part == 1 ? sb->btn_hover_style : sb->btn_style);
		tui_canvas_put(c, r.x + r.w - 1, r.y, CHAR_RIGHT, sb->hover_part == 2 ? sb->btn_hover_style : sb->btn_style);
		tui_canvas_hline(c, track_start, r.y, track_len, CHAR_TRACK_H, sb->track_style);
		tui_canvas_hline(c, thumb_r.x, thumb_r.y, thumb_r.w, CHAR_THUMB_H, sb->thumb_style);
	}
}

static int scrollbar_handle_mouse(tui_widget *base, tui_mouse_event ev, int x, int y) {
	tui_scrollbar *sb = (tui_scrollbar *)base;
	if (!tui_rect_contains(sb->base.rect, x, y) && !sb->is_dragging) return 0;
	if (sb->total <= sb->visible) return 0;

	tui_rect thumb_r;
	int track_start, track_len;
	get_thumb_rect(sb, &thumb_r, &track_start, &track_len);
	int max_offset = sb->total - sb->visible;

	if (ev == TUI_MOUSE_EVENT_MOVE) {
		if (sb->is_dragging) {
			int dy = y - sb->drag_start_y;
			int move_offset = (dy * max_offset) / (track_len - (sb->orientation == TUI_SCROLLBAR_VERTICAL ? thumb_r.h : thumb_r.w));
			int new_off = sb->drag_start_offset + move_offset;
			if (new_off < 0) new_off = 0;
			if (new_off > max_offset) new_off = max_offset;
			if (new_off != sb->offset) {
				sb->offset = new_off;
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, sb->offset);
			}
			return 1;
		}

		int old_hover = sb->hover_part;
		if (tui_rect_contains(thumb_r, x, y)) sb->hover_part = 3;
		else if (sb->orientation == TUI_SCROLLBAR_VERTICAL && y == sb->base.rect.y) sb->hover_part = 1;
		else if (sb->orientation == TUI_SCROLLBAR_VERTICAL && y == sb->base.rect.y + sb->base.rect.h - 1) sb->hover_part = 2;
		else if (sb->orientation == TUI_SCROLLBAR_HORIZONTAL && x == sb->base.rect.x) sb->hover_part = 1;
		else if (sb->orientation == TUI_SCROLLBAR_HORIZONTAL && x == sb->base.rect.x + sb->base.rect.w - 1) sb->hover_part = 2;
		else sb->hover_part = 0;
		return (old_hover != sb->hover_part);
	}

	if (ev == TUI_MOUSE_EVENT_PRESS) {
		if (tui_rect_contains(thumb_r, x, y)) {
			sb->is_dragging = 1;
			sb->drag_start_y = y;
			sb->drag_start_offset = sb->offset;
			return 1;
		}
		return 0;
	}

	if (ev == TUI_MOUSE_EVENT_RELEASE) {
		if (sb->is_dragging) {
			sb->is_dragging = 0;
			return 1;
		}
		return 0;
	}

	if (ev == TUI_MOUSE_EVENT_CLICK) {
		int delta = (sb->visible > 1) ? sb->visible - 1 : 1; /* Salto de página */
		if (sb->orientation == TUI_SCROLLBAR_VERTICAL) {
			if (y == sb->base.rect.y) {
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, sb->offset > 0 ? sb->offset - 1 : 0);
				return 1;
			}
			if (y == sb->base.rect.y + sb->base.rect.h - 1) {
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, sb->offset < max_offset ? sb->offset + 1 : max_offset);
				return 1;
			}
			if (y < thumb_r.y) {
				int n = sb->offset - delta; if (n < 0) n = 0;
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, n);
				return 1;
			}
			if (y > thumb_r.y + thumb_r.h) {
				int n = sb->offset + delta; if (n > max_offset) n = max_offset;
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, n);
				return 1;
			}
		}
	}
	return 0;
}

static void scrollbar_destroy(tui_widget *base) { free(base); }

tui_scrollbar *tui_scrollbar_new(tui_scrollbar_orientation dir, tui_scroll_cb cb, void *user) {
	tui_scrollbar *sb = calloc(1, sizeof(*sb));
	if (!sb) return NULL;
	sb->base.vt.draw = scrollbar_draw;
	sb->base.vt.handle_mouse = scrollbar_handle_mouse;
	sb->base.vt.destroy = scrollbar_destroy;
	sb->orientation = dir;
	sb->on_scroll = cb;
	sb->on_scroll_user = user;
	sb->track_style = tui_style_make(TUI_COLOR_DEFAULT, TUI_COLOR_DEFAULT, TUI_ATTR_DIM);
	sb->thumb_style = tui_style_make(TUI_COLOR_DEFAULT, TUI_COLOR_DEFAULT, TUI_ATTR_BOLD);
	sb->btn_style = tui_style_default();
	sb->btn_hover_style = tui_style_make(TUI_COLOR_DEFAULT, TUI_COLOR_DEFAULT, TUI_ATTR_REVERSE);
	return sb;
}

void tui_scrollbar_set_state(tui_scrollbar *sb, int total, int visible, int offset) {
	if (!sb) return;
	sb->total = total;
	sb->visible = visible;
	sb->offset = offset;
}
