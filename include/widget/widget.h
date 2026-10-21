#ifndef FLAVOR_WIDGET_H
#define FLAVOR_WIDGET_H

#include "core/canvas.h"

/*
 * widget/widget.h - Base interface for all widgets.
 *
 * Every concrete widget (window, list, button, ...) starts with a
 * tui_widget as its first member. This is single inheritance in C:
 * a tui_widget* pointing to a concrete widget can be safely cast back
 * to the concrete type because the base lives at offset zero.
 *
 * The vtable pattern:
 *   Each widget assigns function pointers for draw / handle_key /
 *   handle_mouse / destroy. Wrappers in this header dispatch through
 *   the vtable. Callers never touch the pointers directly, which
 *   keeps user code free of the function-pointer noise.
 *
 * Focus model:
 *   The `focused` flag is advisory. Each widget decides what it means
 *   (highlight, accept keys, draw a cursor, ...). Containers are
 *   responsible for setting and clearing it as focus moves.
 */

typedef struct tui_widget tui_widget;

/*
 * tui_mouse_event - Event kind delivered to widgets.
 *
 * MOVE    : pointer motion. Used to update hover states.
 * CLICK   : a complete click (press + release on the same cell).
 * PRESS   : button pressed down. Needed for drag interactions.
 * RELEASE : button released. Needed to end a drag.
 *
 * Ordering guarantees:
 *   - A widget that returns 1 from a PRESS handler can expect the
 *     matching RELEASE, even if the pointer leaves its rect in
 *     between. This is what makes scrollbar drag work.
 *   - CLICK is delivered after a matching PRESS+RELEASE pair on the
 *     same cell. Widgets that handle PRESS and RELEASE usually do
 *     not need to handle CLICK as well.
 */
typedef enum {
	TUI_MOUSE_EVENT_CLICK,
	TUI_MOUSE_EVENT_MOVE,
	TUI_MOUSE_EVENT_PRESS,
	TUI_MOUSE_EVENT_RELEASE
} tui_mouse_event;

/*
 * tui_widget_vtable - Per-widget implementations of the widget
 *                     interface.
 *
 * draw:
 *   Render the widget on the given canvas. Coordinates are absolute.
 *   Must not allocate or hold references to the canvas.
 *
 * handle_key:
 *   Process a key. Return 1 if consumed, 0 to let the parent try.
 *   Containers should offer keys to the focused child first, then
 *   handle navigation keys (Tab, Shift-Tab) themselves.
 *
 * handle_mouse:
 *   Process a mouse event. Return 1 if consumed, 0 to let the parent
 *   try. Containers should test their own hit areas first, then
 *   forward to children. A widget returning 1 from PRESS must handle
 *   the matching RELEASE even outside its rect.
 *
 * destroy:
 *   Free the widget and any resources it owns. Must not free children
 *   unless documented otherwise (containers do not own their
 *   children; the caller owns every widget and frees them explicitly).
 */
typedef struct tui_widget_vtable {
	void  (*draw)        (tui_widget *self, tui_canvas *c);
	int   (*handle_key)  (tui_widget *self, int key);
	int   (*handle_mouse)(tui_widget *self, tui_mouse_event ev,
						  int x, int y);
	void  (*destroy)     (tui_widget *self);
} tui_widget_vtable;

struct tui_widget {
	tui_widget_vtable vt;
	tui_rect          rect;     /* absolute screen position and size */
	int               focused;  /* 0 = not focused, nonzero = focused */
};

/* ---- Dispatch wrappers ---- */

static inline void tui_widget_draw(tui_widget *w, tui_canvas *c)
{
	if (w && w->vt.draw) w->vt.draw(w, c);
}

static inline int tui_widget_handle_key(tui_widget *w, int key)
{
	if (w && w->vt.handle_key) return w->vt.handle_key(w, key);
	return 0;
}

static inline int tui_widget_handle_mouse(tui_widget *w, tui_mouse_event ev,
										  int x, int y)
{
	if (w && w->vt.handle_mouse)
		return w->vt.handle_mouse(w, ev, x, y);
	return 0;
}

static inline void tui_widget_destroy(tui_widget *w)
{
	if (w && w->vt.destroy) w->vt.destroy(w);
}

#endif /* FLAVOR_WIDGET_H */
