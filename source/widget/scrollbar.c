#include "widget/scrollbar.h"
#include <stdlib.h>

/*
 * scrollbar.c - Implementation of the standalone scrollbar widget.
 *
 * The scrollbar visualizes a scrollable range (where `total` > `visible`)
 * and translates mouse gestures into offset changes. It does not own
 * the content; it only reports the requested offset changes via a
 * callback.
 *
 * Interaction model:
 *   - Click on the arrows: scroll by one line.
 *   - Click on the track (above/below thumb): page up / page down.
 *   - Drag the thumb: continuous proportional scroll.
 *   - Hover: updates visual state for the parts under the pointer.
 */

/*
 * Scrollbar glyphs.
 *   Block characters for the thumb so it stands out clearly.
 *   Box-drawing for the track so it blends into the background.
 */
#define CHAR_UP      0x25B2   /* ▲ */
#define CHAR_DOWN    0x25BC   /* ▼ */
#define CHAR_LEFT    0x25C0   /* ◀ */
#define CHAR_RIGHT   0x25B6   /* ▶ */
#define CHAR_TRACK_V 0x2502   /* │ */
#define CHAR_TRACK_H 0x2500   /* ─ */
#define CHAR_THUMB_V 0x2588   /* █ */
#define CHAR_THUMB_H 0x2501   /* ━ */

/*
 * get_thumb_rect - Compute the current thumb geometry.
 *
 * Thumb size math:
 *   track_len = total cells available for the thumb
 *   thumb_h   = (track_len * visible) / total
 *
 *   This is a proportional representation: if visible is half of
 *   total, the thumb is half the track length. Minimum 1 cell so
 *   it is always visible.
 *
 * Thumb position math:
 *   max_offset = total - visible
 *   thumb_y    = track_start + (offset * (track_len - thumb_h)) / max_offset
 *
 *   When offset == 0,      thumb_y = track_start (top).
 *   When offset == max,    thumb_y = track_start + track_len - thumb_h
 *                                 (bottom).
 *
 *   The interpolation is linear, so the thumb moves smoothly.
 */
static void get_thumb_rect(const flv_scrollbar *sb, flv_rect *out_rect,
						   int *out_track_start, int *out_track_len)
{
	flv_rect r = sb->base.rect;
	int max_offset = sb->total - sb->visible;
	if (max_offset < 1) max_offset = 1;

	if (sb->orientation == FLV_SCROLLBAR_VERTICAL)
	{
		int track_len = r.h - 2;
		if (track_len < 1) track_len = 1;

		int thumb_h = (track_len * sb->visible) / sb->total;
		if (thumb_h < 1) thumb_h = 1;

		int thumb_y = r.y + 1 +
			(sb->offset * (track_len - thumb_h)) / max_offset;

		*out_track_start = r.y + 1;
		*out_track_len   = track_len;
		*out_rect = flv_rect_make(r.x, thumb_y, 1, thumb_h);
	}
	else
	{
		int track_len = r.w - 2;
		if (track_len < 1) track_len = 1;

		int thumb_w = (track_len * sb->visible) / sb->total;
		if (thumb_w < 1) thumb_w = 1;

		int thumb_x = r.x + 1 +
		(sb->offset * (track_len - thumb_w)) / max_offset;

		*out_track_start = r.x + 1;
		*out_track_len   = track_len;
		*out_rect = flv_rect_make(thumb_x, r.y, thumb_w, 1);
	}
}

/*
 * scrollbar_draw - Render the scrollbar on the canvas.
 *
 * When disabled, all styles (track, thumb, buttons) are dimmed
 * locally without mutating the user's configured styles.
 *
 * The scrollbar is drawn differently based on its orientation:
 *   Vertical:   [▲] at the top, [▼] at the bottom, track and thumb in between.
 *   Horizontal: [◀] on the left, [▶] on the right, track and thumb in between.
 */
static void scrollbar_draw(flv_widget *base, flv_canvas *c)
{
	flv_scrollbar *sb = (flv_scrollbar *)base;
	flv_rect r = sb->base.rect;

	if (r.w <= 0 || r.h <= 0) return;
	if (sb->total <= sb->visible) return;   /* no scrollbar needed */

	flv_rect thumb_r;
	int track_start, track_len;
	get_thumb_rect(sb, &thumb_r, &track_start, &track_len);

	/*
	 * Local style copies so we can dim every part when disabled
	 * without mutating the user's configured styles.
	 */
	flv_style track_st = sb->track_style;
	flv_style thumb_st = sb->thumb_style;
	flv_style btn_st   = sb->btn_style;
	flv_style btn_h_st = sb->btn_hover_style;

	if (!sb->base.enabled)
	{
		track_st.attrs |= FLV_ATTR_DIM;
		thumb_st.attrs |= FLV_ATTR_DIM;
		btn_st.attrs   |= FLV_ATTR_DIM;
		btn_h_st.attrs |= FLV_ATTR_DIM;
	}

	/*
	 * The scrollbar has three parts:
	 *
	 *   [▲] <- up arrow   (row 0)
	 *   [│] <- track      (rows 1 to h-2)
	 *   [▼] <- down arrow (row h-1)
	 */
	if (sb->orientation == FLV_SCROLLBAR_VERTICAL)
	{
		flv_canvas_put(c, r.x, r.y, CHAR_UP,
					   sb->hover_part == 1 ? btn_h_st : btn_st);
		flv_canvas_put(c, r.x, r.y + r.h - 1, CHAR_DOWN,
					   sb->hover_part == 2 ? btn_h_st : btn_st);
		flv_canvas_vline(c, r.x, track_start, track_len,
						 CHAR_TRACK_V, track_st);
		flv_canvas_vline(c, thumb_r.x, thumb_r.y, thumb_r.h,
						 CHAR_THUMB_V, thumb_st);
	}
	else
	{
		flv_canvas_put(c, r.x, r.y, CHAR_LEFT,
					   sb->hover_part == 1 ? btn_h_st : btn_st);
		flv_canvas_put(c, r.x + r.w - 1, r.y, CHAR_RIGHT,
					   sb->hover_part == 2 ? btn_h_st : btn_st);
		flv_canvas_hline(c, track_start, r.y, track_len,
						 CHAR_TRACK_H, track_st);
		flv_canvas_hline(c, thumb_r.x, thumb_r.y, thumb_r.w,
						 CHAR_THUMB_H, thumb_st);
	}
}

/*
 * scrollbar_handle_mouse - Process mouse input.
 *
 * This function handles complex drag math, hover detection, and
 * click-to-scroll behavior.
 *
 * Dragging:
 *   Once a drag starts (PRESS on thumb), the scrollbar accepts MOVE
 *   events even if the pointer leaves its rect. The new offset is
 *   calculated proportionally based on the distance moved relative
 *   to the available track length.
 *
 * Clicking:
 *   Clicking the arrows scrolls by one line.
 *   Clicking the track pages up/down by `visible - 1` lines.
 */
static int scrollbar_handle_mouse(flv_widget *base, flv_mouse_event ev,
								  int x, int y)
{
	flv_scrollbar *sb = (flv_scrollbar *)base;
	if (!sb->base.enabled)
	{
		sb->is_dragging = 0;
		return 0;
	}

	/*
	 * Accept events outside our rect while dragging: the whole point
	 * of drag is that the pointer can leave the widget and come back
	 * without losing the drag.
	 */
	if (!flv_rect_contains(sb->base.rect, x, y) && !sb->is_dragging)
		return 0;
	if (sb->total <= sb->visible) return 0;

	flv_rect thumb_r;
	int track_start, track_len;
	get_thumb_rect(sb, &thumb_r, &track_start, &track_len);
	int max_offset = sb->total - sb->visible;

	if (ev == FLV_MOUSE_EVENT_MOVE)
	{
		if (sb->is_dragging)
		{
			int move_offset = 0;
			/*
			 * Drag math:
			 *   dy = pixels moved since PRESS
			 *   denom = pixels the thumb can move
			 *   move_offset = (dy * max_offset) / denom
			 *
			 *   We add move_offset to drag_start_offset to compute
			 *   the new offset, then clamp to [0, max_offset].
			 */
			if (sb->orientation == FLV_SCROLLBAR_VERTICAL)
			{
				int dy = y - sb->drag_start_y;
				int denom = track_len - thumb_r.h;
				move_offset = (denom > 0) ? (dy * max_offset) / denom : 0;
			}
			else
			{
				int dx = x - sb->drag_start_x;
				int denom = track_len - thumb_r.w;
				move_offset = (denom > 0) ? (dx * max_offset) / denom : 0;
			}

			int new_off = sb->drag_start_offset + move_offset;
			if (new_off < 0) new_off = 0;
			if (new_off > max_offset) new_off = max_offset;

			if (new_off != sb->offset)
			{
				sb->offset = new_off;
				if (sb->on_scroll)
					sb->on_scroll(sb->on_scroll_user, sb->offset);
			}
			return 1;
		}

		/* Hover detection: which part is under the pointer? */
		int old_hover = sb->hover_part;
		if (flv_rect_contains(thumb_r, x, y))
			sb->hover_part = 3;
		else if (sb->orientation == FLV_SCROLLBAR_VERTICAL)
		{
			if (y == sb->base.rect.y) sb->hover_part = 1;
			else if (y == sb->base.rect.y + sb->base.rect.h - 1) sb->hover_part = 2;
			else sb->hover_part = 0;
		}
		else
		{
			if (x == sb->base.rect.x) sb->hover_part = 1;
			else if (x == sb->base.rect.x + sb->base.rect.w - 1) sb->hover_part = 2;
			else sb->hover_part = 0;
		}
		return (old_hover != sb->hover_part);
	}

	if (ev == FLV_MOUSE_EVENT_PRESS)
	{
		if (flv_rect_contains(thumb_r, x, y))
		{
			sb->is_dragging       = 1;
			sb->drag_start_x      = x;
			sb->drag_start_y      = y;
			sb->drag_start_offset = sb->offset;
			return 1;
		}
		return 0;
	}

	if (ev == FLV_MOUSE_EVENT_RELEASE)
	{
		if (sb->is_dragging)
		{
			sb->is_dragging = 0;
			return 1;
		}
		return 0;
	}

	if (ev == FLV_MOUSE_EVENT_CLICK)
	{
		/*
		 * Safety net: if we were in a drag state and the release event
		 * never arrived as a separate event (some terminals coalesce
		 * PRESS+RELEASE into a single CLICKED event), the CLICK marks
		 * the end of the interaction. Clear the drag state so future
		 * MOVE events outside this scrollbar do not continue to scroll.
		 */
		if (sb->is_dragging)
		{
			sb->is_dragging = 0;
		}
		/*
		 * Page step math:
		 *   delta = visible - 1, so the user sees one row of overlap
		 *   between pages. This is the same behavior as in most
		 *   editors and pagers (Page Down shows the last line of the
		 *   previous page as the first line of the new one).
		 */
		int delta = (sb->visible > 1) ? sb->visible - 1 : 1;

		if (sb->orientation == FLV_SCROLLBAR_VERTICAL)
		{
			/* Click on the up arrow: scroll up one row. */
			if (y == sb->base.rect.y)
			{
				if (sb->on_scroll)
				{
					sb->on_scroll(sb->on_scroll_user,
								  sb->offset > 0 ? sb->offset - 1 : 0);
				}
				return 1;
			}
			/* Click on the down arrow: scroll down one row. */
			if (y == sb->base.rect.y + sb->base.rect.h - 1)
			{
				if (sb->on_scroll)
				{
					sb->on_scroll(sb->on_scroll_user,
								  sb->offset < max_offset
								  ? sb->offset + 1 : max_offset);
				}
				return 1;
			}
			/* Click above the thumb: page up. */
			if (y < thumb_r.y)
			{
				int n = sb->offset - delta;
				if (n < 0) n = 0;
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, n);
				return 1;
			}
			/* Click below the thumb: page down. */
			if (y >= thumb_r.y + thumb_r.h)
			{
				int n = sb->offset + delta;
				if (n > max_offset) n = max_offset;
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, n);
				return 1;
			}
		}
		else /* HORIZONTAL */
		{
			if (x == sb->base.rect.x)
			{
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, sb->offset > 0 ? sb->offset - 1 : 0);
				return 1;
			}
			if (x == sb->base.rect.x + sb->base.rect.w - 1)
			{
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, sb->offset < max_offset ? sb->offset + 1 : max_offset);
				return 1;
			}
			if (x < thumb_r.x)
			{
				int n = sb->offset - delta; if (n < 0) n = 0;
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, n);
				return 1;
			}
			if (x >= thumb_r.x + thumb_r.w)
			{
				int n = sb->offset + delta; if (n > max_offset) n = max_offset;
				if (sb->on_scroll) sb->on_scroll(sb->on_scroll_user, n);
				return 1;
			}
		}
	}
	return 0;
}

/*
 * scrollbar_destroy - Free the scrollbar widget.
 */
static void scrollbar_destroy(flv_widget *base)
{
	free(base);
}

/*
 * flv_scrollbar_new - Allocate and initialize a scrollbar.
 */
flv_scrollbar *flv_scrollbar_new(flv_scrollbar_orientation dir,
								 flv_scroll_cb cb, void *user)
{
	flv_scrollbar *sb = calloc(1, sizeof(*sb));
	if (!sb) return NULL;

	sb->base.type            = FLV_WIDGET_TYPE_SCROLLBAR;
	sb->base.vt.draw         = scrollbar_draw;
	sb->base.vt.handle_mouse = scrollbar_handle_mouse;
	sb->base.vt.get_children = NULL;
	sb->base.vt.destroy      = scrollbar_destroy;

	/* Widgets are enabled by default; calloc leaves this at 0. */
	sb->base.enabled = 1;
	sb->base.tab_stop = 0;  // scrollbar is never a TAB stop

	sb->orientation    = dir;
	sb->on_scroll      = cb;
	sb->on_scroll_user = user;

	sb->track_style = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
									 FLV_ATTR_DIM);
	sb->thumb_style = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
									 FLV_ATTR_BOLD);
	sb->btn_style   = flv_style_default();
	sb->btn_hover_style = flv_style_make(FLV_COLOR_DEFAULT, FLV_COLOR_DEFAULT,
										 FLV_ATTR_REVERSE);

	/* Default disabled state: normal style + DIM attribute. */
	flv_widget_init_disabled_from_normal(&sb->base);
	/* Default clicked state: normal style + REVERSE attribute */
	flv_widget_init_pressed_from_normal(&sb->base);

	return sb;
}

/*
 * flv_scrollbar_set_state - Synchronize the scrollbar with its owner.
 *
 * Must be called before every draw, after the owner has updated its
 * own offset in response to keyboard input or application logic.
 */
void flv_scrollbar_set_state(flv_scrollbar *sb, int total, int visible,
							 int offset)
{
	if (!sb) return;
	sb->total   = total;
	sb->visible = visible;
	sb->offset  = offset;
}
