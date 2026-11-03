#ifndef FLAVOR_SCROLLBAR_H
#define FLAVOR_SCROLLBAR_H

#include "widget.h"

/*
 * widget/scrollbar.h - Standalone scrollbar widget.
 *
 * A scrollbar is a thin widget that visualizes a scrollable range
 * (content larger than the viewport) and translates mouse gestures
 * into offset changes. It is intentionally independent of any
 * specific container: a list, a text area, a scrollable window, or a
 * terminal multiplexer can all embed it.
 *
 * Interaction model:
 *   - Click on the up/down arrows: scroll by one line.
 *   - Click on the track above/below the thumb: page up / page down.
 *   - Press on the thumb and drag: continuous proportional scroll.
 *   - Hover on any part updates the visual state.
 *
 *   The scrollbar never handles keyboard input. The owning widget is
 *   responsible for arrow / page / home / end keys and must call
 *   flv_scrollbar_set_state() before each draw to keep the visuals
 *   in sync with the offset.
 *
 * State ownership:
 *   The scrollbar does not own the content. It receives total,
 *   visible, and offset through flv_scrollbar_set_state(). When the
 *   user interacts, it calls the registered callback with the new
 *   offset; the owning widget applies it to its own state and next
 *   draw picks up the change.
 */

typedef enum {
	FLV_SCROLLBAR_VERTICAL,
	FLV_SCROLLBAR_HORIZONTAL
} flv_scrollbar_orientation;

/*
 * flv_scroll_cb - Callback invoked when the user changes the offset.
 *
 *   user       : pointer registered at construction time
 *   new_offset : the requested top of the viewport (>= 0)
 *
 * The owning widget is responsible for clamping `new_offset` to its
 * own valid range. The scrollbar already clamps to [0, total - visible]
 * before invoking the callback, so additional clamping is only needed
 * if the widget has a different range than the one it reported.
 */
typedef void (*flv_scroll_cb)(void *user, int new_offset);

typedef struct flv_scrollbar {
	flv_widget base;
	flv_scrollbar_orientation orientation;

	/* --- Range, injected by the owner --------------------------- */
	int total;      /* total number of items / lines in the content */
	int visible;    /* number of items / lines currently visible    */
	int offset;     /* current top of the viewport                  */

	/* --- Drag state --------------------------------------------- */
	int is_dragging;
	int drag_start_x;         /* poiter position at PRESS (x-axis)  */
	int drag_start_y;         /* pointer position at PRESS (y-axis) */
	int drag_start_offset;    /* offset at PRESS, for delta math    */

	/* --- Hover state -------------------------------------------- */
	int hover_part;           /* 0=none, 1=up, 2=down, 3=thumb      */

	/* --- Styles -------------------------------------------------- */
	flv_style track_style;
	flv_style thumb_style;
	flv_style btn_style;
	flv_style btn_hover_style;

	/* --- Callback ------------------------------------------------ */
	flv_scroll_cb on_scroll;
	void         *on_scroll_user;
} flv_scrollbar;

/*
 * flv_scrollbar_new - Allocate a scrollbar.
 *
 * `cb` is called whenever the user changes the offset. `user` is
 * passed through unchanged. Returns NULL on OOM.
 */
flv_scrollbar *flv_scrollbar_new(flv_scrollbar_orientation dir,
								 flv_scroll_cb cb, void *user);

/*
 * flv_scrollbar_set_state - Synchronize the scrollbar with its owner.
 *
 * Must be called before every draw, after the owner has updated its
 * own offset in response to keyboard input or application logic.
 * Without this call, the scrollbar's thumb would be stale.
 */
void flv_scrollbar_set_state(flv_scrollbar *sb, int total, int visible,
							 int offset);

#endif /* FLAVOR_SCROLLBAR_H */
