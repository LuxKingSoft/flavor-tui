#ifndef FLAVOR_WIDGET_H
#define FLAVOR_WIDGET_H

#include <stdio.h>

#include "core/canvas.h"
#include "border.h"

/*
 * widget/widget.h - Base interface for all widgets.
 *
 * Every concrete widget (window, list, button, ...) starts with a
 * flv_widget as its first member. This is single inheritance in C:
 * a flv_widget* pointing to a concrete widget can be safely cast back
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
 *
 * Layout hints:
 *   Every widget carries per-widget layout hints that its parent
 *   container (layout or form) consults when positioning it:
 *
 *     margin  : external spacing on all four sides. Reduces the
 *               slot the widget can occupy. Default 0,0,0,0.
 *     align   : cross-axis alignment within the slot. Only used
 *               when the container's stretch_width is 0. In a
 *               vertical layout it controls horizontal placement
 *               (LEFT/CENTER/RIGHT). In a horizontal layout it
 *               controls vertical placement (TOP, MIDDLE, BOTTOM).
 *               Default is LEFT for horizontal placement and TOP
 *               for vertical placement.
 *
 *   `stretch_width` lives on the container, not the widget: it is
 *   a policy of the parent, not a preference of the child.
 *
 * Events:
 *   All the following callbacks are optional and NULL by default.
 *   They are triggered through the inline helpers of this header, which
 *   the ONLY correct way to change the associated state:
 *
 *     on_focus_in       / on_focus_out       via flv_widget_set_focused()
 *     on_activate                            via flv_widget_emit_activate()
 *     on_content_change                      via flv_widget_emit_content_change()
 *
 *   Assigning w->focused directly skips the callbacks and is not
 *   recommended. Assigning w->enabled directly is also not recommended: use
 *   flv_widget_set_enabled(), which clears the focus if necessary.
 */

typedef struct flv_widget flv_widget;

/*
 * flv_mouse_event - Event kind delivered to widgets.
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
	FLV_MOUSE_EVENT_CLICK,
	FLV_MOUSE_EVENT_MOVE,
	FLV_MOUSE_EVENT_PRESS,
	FLV_MOUSE_EVENT_RELEASE
} flv_mouse_event;

/*
 * flv_align - Cross-axis alignment within a layout slot.
 */
typedef enum {
	FLV_ALIGN_LEFT,   FLV_ALIGN_TOP = 0,     /* vertical: left   | horizontal: top    */
	FLV_ALIGN_CENTER, FLV_ALIGN_MIDDLE = 1,  /* vertical: center | horizontal: middle */
	FLV_ALIGN_RIGHT,  FLV_ALIGN_BOTTOM = 2   /* vertical: right  | horizontal: bottom */
} flv_align;

/*
 * flv_margin - External spacing around a widget, in cells.
 * All fields default to 0.
 */
typedef struct {
	int top;
	int right;
	int bottom;
	int left;
} flv_margin;

/*
 * flv_widget_state - The visual state of a widget.
 * Contains the border and background style for a specific state.
 */
typedef struct {
	flv_border_style border;
	flv_style        border_color;
	flv_style        bg;
} flv_widget_state;

/*
 * flv_widget_theme - The three standard states for any widget.
 */
typedef struct {
	flv_widget_state normal;
	flv_widget_state hover;
	flv_widget_state focused;
	flv_widget_state disabled;
} flv_widget_theme;

/*
 * flv_widget_event_fn - Common signature of all widget event system callbacks.
 */
typedef void (*flv_widget_event_fn)(flv_widget *self, void *user);

/*
 * flv_widget_vtable - Per-widget implementations of the widget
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
typedef struct flv_widget_vtable {
	void  (*draw)        (flv_widget *self, flv_canvas *c);
	int   (*handle_key)  (flv_widget *self, int key);
	int   (*handle_mouse)(flv_widget *self, flv_mouse_event ev,
						  int x, int y);
	void  (*destroy)     (flv_widget *self);
} flv_widget_vtable;

struct flv_widget {
	flv_widget_vtable vt;
	flv_rect          rect;     /* absolute screen position and size     */
	int               focused;  /* 0 = not focused, nonzero = focused    */
	int               hovered;  /* Tracked automatically by mouse events */
	int               enabled;  /* 0 = disabled, 1 = enabled             */
	flv_widget_theme  theme;    /* Universal visual styles               */
	int               tab_stop; /* 0 = do not participate                */
	void             *user_data;

	/* --- Events (Optional) --------------------------- */
	flv_widget_event_fn on_focus_in;
	flv_widget_event_fn on_focus_out;
	flv_widget_event_fn on_activate;
	flv_widget_event_fn on_content_change;
	flv_widget_event_fn on_click;

	void *on_focus_in_user;
	void *on_focus_out_user;
	void *on_activate_user;
	void *on_content_change_user;
	void *on_click_user;

	/* --- Layout hints (used by parent containers) ------------- */
	flv_margin        margin;   /* outer margin (all four sides) default {0, 0, 0, 0} */
	flv_align         align;    /* alignment default FLV_ALIGN_LEFT */
};

/*
 * Mouse capture.
 *
 * El dispatcher implementa una captura implícita para que los gestos
 * de arrastre funcionen sin que cada widget tenga que defenderse de
 * sus hermanos:
 *
 *   - Si un widget retorna 1 desde su handler de PRESS, queda como
 *     objetivo de captura.
 *   - Mientras hay captura, los eventos MOVE / RELEASE / CLICK se
 *     enrutan directamente al capturado, saltándose el árbol.
 *   - La captura se libera al entregar el RELEASE o CLICK al
 *     capturado, y también si el capturado se destruye.
 *
 * Efecto neto: un widget que "agarra" el ratón con PRESS tiene
 * garantizado ver todos los MOVE y el RELEASE final, esté donde esté
 * el puntero. Esto es lo que hace que arrastrar el thumb de un
 * scrollbar (o un futuro slider / splitter) funcione sin parches
 * locales.
 *
 * Retornar 1 desde un PRESS es, por tanto, un compromiso: el widget
 * recibirá eventos hasta el RELEASE. Los widgets que solo se
 * interesan por el click inicial (una fila de lista que se selecciona
 * al pulsar) deben retornar 0 y actuar en CLICK.
 *
 * La captura es global al proceso y no thread-safe; ncurses tampoco
 * lo es.
 */
flv_widget *flv_widget_mouse_capture(void);
void flv_widget_set_mouse_capture(flv_widget *w);

/*
 * flv_widget_effective_margin - Resolve the effective margin of a
 * child inside a container that has a default `child_margin`.
 *
 * Rule (used by every container with this behavior, currently
 * flv_form and flv_layout):
 *
 *   - If the child sets a non-zero margin on a side, that value wins.
 *   - Otherwise the container's `child_margin` is used on that side.
 *
 * Pass the container's `child_margin` as `default_margin`. The
 * container then uses the returned flv_margin directly when placing
 * the child, so the rule lives here instead of being duplicated per
 * container. Example with default_margin = 1:
 *
 *   child->margin = {0, 0, 0, 0}  -> {1, 1, 1, 1}
 *   child->margin = {0, 0, 0, 3}  -> {1, 1, 1, 3}
 *   child->margin = {2, 0, 0, 1}  -> {2, 1, 1, 1}
 *
 * Not applicable to containers without a `child_margin` (e.g. a
 * window, which only respects the child's own base.margin).
 */
static inline flv_margin flv_widget_effective_margin(const flv_widget *c,
													 int default_margin)
{
	flv_margin m;
	m.top    = c->margin.top    ? c->margin.top    : default_margin;
	m.right  = c->margin.right  ? c->margin.right  : default_margin;
	m.bottom = c->margin.bottom ? c->margin.bottom : default_margin;
	m.left   = c->margin.left   ? c->margin.left   : default_margin;
	return m;
}

/* ---- Dispatch wrappers ---- */

static inline void flv_widget_draw(flv_widget *w, flv_canvas *c)
{
	if (w && w->vt.draw) w->vt.draw(w, c);
}

static inline int flv_widget_handle_key(flv_widget *w, int key)
{
	if (w && w->vt.handle_key) return w->vt.handle_key(w, key);
	return 0;
}

/*
 * flv_widget_get_state - Returns the active visual state based on
 * focus and hover status.
 */
static inline flv_widget_state *flv_widget_get_state(flv_widget *w)
{
	if (!w->enabled) return &w->theme.disabled;
	if (w->focused)  return &w->theme.focused;
	if (w->hovered)  return &w->theme.hover;
	return &w->theme.normal;
}

/*
 * flv_widget_init_disabled_from_normal - Inicializa theme.disabled a
 * partir de theme.normal con FLV_ATTR_DIM añadido al bg y al border.
 *
 * Se llama desde el constructor de cada widget, cuando el theme por
 * defecto ya está configurado. El usuario puede luego sobrescribir
 * theme.disabled si quiere un estilo distinto (colores propios,
 * border distinto, etc.). Si más adelante cambia theme.normal, este
 * helper no sincroniza disabled automáticamente; vuelve a llamarlo.
 */
static inline void flv_widget_init_disabled_from_normal(flv_widget *w)
{
	w->theme.disabled = w->theme.normal;
	w->theme.disabled.bg.attrs          |= FLV_ATTR_DIM;
	w->theme.disabled.border_color.attrs |= FLV_ATTR_DIM;
}

/* ---- Focus / enabled / events ---- */

static inline void flv_widget_set_focused(flv_widget *w, int focused)
{
	if (!w) return;
	focused = focused ? 1 : 0;
	if (w->focused == focused) return;
	w->focused = focused;
	if (focused && w->on_focus_in)
		w->on_focus_in(w, w->on_focus_in_user);
	if (!focused && w->on_focus_out)
		w->on_focus_out(w, w->on_focus_out_user);
}

static inline void flv_widget_set_enabled(flv_widget *w, int enabled)
{
	if (!w) return;
	enabled = enabled ? 1 : 0;
	if (w->enabled == enabled) return;
	w->enabled = enabled;
	if (!enabled && w->focused)
		flv_widget_set_focused(w, 0);
}

static inline void flv_widget_emit_activate(flv_widget *w)
{
	if (w && w->on_activate) w->on_activate(w, w->on_activate_user);
}

static inline void flv_widget_emit_content_change(flv_widget *w)
{
	if (w && w->on_content_change)
		w->on_content_change(w, w->on_content_change_user);
}

static inline void flv_widget_emit_click(flv_widget *w)
{
	if (w && w->on_click) w->on_click(w, w->on_click_user);
}

/* ---- Mouse handling ---- */
static inline int flv_widget_handle_mouse(flv_widget *w, flv_mouse_event ev,
										  int x, int y)
{
	if (!w) return 0;

	flv_widget *cap = flv_widget_mouse_capture();
	if (cap && !cap->enabled) {
		flv_widget_set_mouse_capture(NULL);
		cap = NULL;
	}

	if (cap && ev != FLV_MOUSE_EVENT_PRESS) {
		int r = cap->vt.handle_mouse
		? cap->vt.handle_mouse(cap, ev, x, y)
		: 0;

		if (ev == FLV_MOUSE_EVENT_CLICK &&
			cap->on_click &&
			flv_rect_contains(cap->rect, x, y)) {
			flv_widget_emit_click(cap);
		r = 1;
			}

			if (ev == FLV_MOUSE_EVENT_RELEASE || ev == FLV_MOUSE_EVENT_CLICK)
				flv_widget_set_mouse_capture(NULL);
		return r;
	}

	if (!w->enabled) return 0;

	int r = w->vt.handle_mouse
	? w->vt.handle_mouse(w, ev, x, y)
	: 0;

	if (ev == FLV_MOUSE_EVENT_CLICK &&
		w->on_click &&
		flv_rect_contains(w->rect, x, y)) {
		flv_widget_emit_click(w);
	r = 1;
		}

		if (ev == FLV_MOUSE_EVENT_PRESS && r && !flv_widget_mouse_capture())
			flv_widget_set_mouse_capture(w);

	return r;
}

static inline void flv_widget_destroy(flv_widget *w)
{
	if (!w) return;
	if (flv_widget_mouse_capture() == w)
		flv_widget_set_mouse_capture(NULL);
	if (w->vt.destroy) w->vt.destroy(w);
}

#endif /* FLAVOR_WIDGET_H */
