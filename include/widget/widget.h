#ifndef TUI_WIDGET_H
#define TUI_WIDGET_H

#include "core/canvas.h"

/*
 * tui/widget.h - Base interface for all widgets.
 */

typedef struct tui_widget tui_widget;

/*
 * tui_mouse_event - Event kind delivered to widgets.
 *
 * MOVE  : mouse motion. Only used to update hover state.
 * CLICK : a full click. Fires the widget's action.
 */
typedef enum {
	TUI_MOUSE_EVENT_CLICK,   /* Clic completo (press + release en el mismo lugar) */
	TUI_MOUSE_EVENT_MOVE,    /* Movimiento del ratón */
	TUI_MOUSE_EVENT_PRESS,   /* Botón presionado */
	TUI_MOUSE_EVENT_RELEASE  /* Botón liberado */
} tui_mouse_event;

typedef struct tui_widget_vtable {
	void     (*draw)   (tui_widget *self, tui_canvas *c);
	int      (*handle_key)(tui_widget *self, int key);
	/*
	 * handle_mouse - Process a mouse event.
	 *
	 * Return 1 if the widget handled the event (and needs a redraw),
	 * 0 otherwise. Containers must route unhandled events to their
	 * children before returning 0.
	 */
	int      (*handle_mouse)(tui_widget *self, tui_mouse_event ev,
							 int x, int y);
	void     (*destroy)(tui_widget *self);
} tui_widget_vtable;

struct tui_widget {
	tui_widget_vtable vt;
	tui_rect          rect;
	int               focused;
};

/* ---- Convenience wrappers ---- */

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
	if (w && w->vt.handle_mouse) return w->vt.handle_mouse(w, ev, x, y);
	return 0;
}

static inline void tui_widget_destroy(tui_widget *w)
{
	if (w && w->vt.destroy) w->vt.destroy(w);
}

#endif /* TUI_WIDGET_H */
