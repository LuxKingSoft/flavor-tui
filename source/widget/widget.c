#include <stdio.h>
#include "widget/widget.h"

/*
 * widget.c - Core widget implementation file.
 *
 * This file currently only holds the global mouse capture state.
 * The rest of the widget logic is implemented as static inline
 * functions in widget.h for performance and simplicity.
 */

/*
 * Global mouse capture state.
 *
 * Defined here (and not in the header) to maintain a single instance
 * per process. ncurses is global and not thread-safe, so a static
 * variable fits the rest of the architecture.
 *
 * When a widget handles a PRESS event and returns 1, the dispatcher
 * sets this pointer. Subsequent MOVE, RELEASE, and CLICK events are
 * routed directly to this widget, bypassing the normal tree traversal.
 * This guarantees that drag gestures (like dragging a scrollbar thumb)
 * work correctly even if the pointer leaves the widget's rect.
 */
static flv_widget *g_mouse_capture = NULL;

/* Default key configuration */
flv_keybindings flv_global_keys = {
	.focus_next = '\t',
	.focus_prev = 0401 /* Shift-Tab */
};

/*
 * flv_widget_mouse_capture - Return the widget currently capturing
 *                            mouse events, or NULL if none.
 */
flv_widget *flv_widget_mouse_capture(void)
{
	return g_mouse_capture;
}

/*
 * flv_widget_set_mouse_capture - Set the widget that will capture
 *                                subsequent mouse events.
 *
 * Pass NULL to release the capture. The dispatcher automatically
 * clears the capture when the RELEASE or CLICK event is delivered
 * to the captured widget.
 */
void flv_widget_set_mouse_capture(flv_widget *w)
{
	g_mouse_capture = w;
}
