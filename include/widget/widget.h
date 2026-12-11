#ifndef FLAVOR_WIDGET_H
#define FLAVOR_WIDGET_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "core/canvas.h"
#include "core/time.h"
#include "event/event.h"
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
 *   is the ONLY correct way to change the associated state:
 *
 *     on_focus_in       / on_focus_out       via flv_widget_set_focused()
 *     on_content_change                      via flv_widget_emit_content_change()
 *     on_click                               via flv_widget_emit_click()
 *   Assigning w->focused directly skips the callbacks and is not
 *   recommended. Assigning w->enabled directly is also not recommended: use
 *   flv_widget_set_enabled(), which clears the focus if necessary.
 */

/*
 * flv_keybindings - Global key bindings for navigation actions.
 *
 * Containers (form, layout, window) interpret these keys as
 * "abstract actions" rather than as physical keys, so a user can
 * remap any of them at startup:
 *
 *     flv_global_keys.focus_down = 'j';   // Vim-style
 *     flv_global_keys.focus_up   = 'k';
 *
 * Setting an entry to -1 disables that action (the key passes
 * through to the next handler unchanged). 0 is a valid key value
 * (FLV_KEY_NULL) and is not treated as "disabled".
 */
typedef struct {
	/* --- Field-to-field cycling (cross-container) --- */
	int focus_next;      /* default: '\t'             */
	int focus_prev;      /* default: FLV_KEY_SHIFT_TAB */

	/* --- Directional focus (intra-container) --- */
	int focus_up;        /* default: FLV_KEY_UP     */
	int focus_down;      /* default: FLV_KEY_DOWN   */

	/* --- Page-wise focus / scroll --- */
	int focus_page_up;   /* default: FLV_KEY_PAGE_UP   */
	int focus_page_down; /* default: FLV_KEY_PAGE_DOWN */

	/* --- Jump to first / last --- */
	int focus_first;     /* default: FLV_KEY_HOME */
	int focus_last;      /* default: FLV_KEY_END  */

	/* --- Click on widget --- */
	int click;        /* default: FLV_KEY_ENTER */
} flv_keybindings;

/* Global variable the user can modify in their main() */
extern flv_keybindings flv_global_keys;

typedef struct flv_widget flv_widget;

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
 * flv_widget_theme - Visual states for any widget.
 *
 * When pressed is visually identical to normal (see
 * flv_widget_state_equal), flv_widget_emit_click() does not start
 * a flash on click: there would be nothing to see. Widgets that
 * want press feedback override theme.active by assigning colors
 * directly.
 */
typedef struct {
	flv_widget_state normal;
	flv_widget_state hover;
	flv_widget_state focus;
	flv_widget_state active;
	flv_widget_state disabled;
} flv_widget_theme;

/*
 * flv_widget_type - Identity tag for widget filtering.
 *
 * Every concrete widget sets its own type in its constructor.
 * The enum is closed for built-in widgets; FLV_WIDGET_TYPE_UNKNOWN
 * is the value for user-defined widgets that do not fit any case
 * (they can still be found via FLV_WIDGET_TYPE_ANY).
 */
typedef enum {
	FLV_WIDGET_TYPE_UNKNOWN = 0,
	FLV_WIDGET_TYPE_WINDOW,
	FLV_WIDGET_TYPE_FORM,
	FLV_WIDGET_TYPE_LAYOUT,
	FLV_WIDGET_TYPE_BUTTON,
	FLV_WIDGET_TYPE_TEXTBOX,
	FLV_WIDGET_TYPE_TEXT,
	FLV_WIDGET_TYPE_LIST,
	FLV_WIDGET_TYPE_SCROLLBAR,
	FLV_WIDGET_TYPE_ANY       /* pseudo-type: match any (for filtering) */
} flv_widget_type;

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
	int   (*handle_mouse)(flv_widget *self, flv_mouse_event ev, int x, int y);

	void  (*focus_first) (flv_widget *self);
	void  (*focus_last)  (flv_widget *self);
	void  (*focus_clear) (flv_widget *self);

	/*
	 * focus_child:
	 *   Give focus to `child`, which MUST be one of self's direct
	 *   children. Update self->focused_index accordingly, un-focus
	 *   the previously focused child (if different), fire the
	 *   on_focus_change callbacks as usual.
	 *
	 *   Programmatic focus bypasses tab_stop and enabled on purpose
	 *   (same as flv_form_focus): the application asking to focus
	 *   an invalid field must not be blocked by those flags.
	 *
	 *   Leaf widgets and containers that do not manage focus
	 *   (window in single-child mode still does) leave this NULL.
	 *   The generic dispatcher falls back to
	 *   flv_widget_set_focused(child, 1) in that case, which
	 *   focuses the child but may leave self->focused_index stale
	 *   until the next Tab navigation recomputes it.
	 *
	 *   Returns 1 if the child was focused, 0 otherwise (child is
	 *   not a direct child, or the container refused for any
	 *   reason).
	 */
	int   (*focus_child) (flv_widget *self, flv_widget *child);

	/*
	 * get_children:
	 *   Return the user-added children of this widget.
	 *
	 *   Containers (window, form, layout) expose their `children[]` array.
	 *   Leaf widgets return 0 / NULL.
	 *
	 *   Internal widgets (a textbox's scrollbars, a list's scrollbar,
	 *   a form's scrollbar) are NOT exposed: they are implementation
	 *   details, not logical descendants. Do not include them.
	 *
	 *   The returned pointer is owned by the widget; do not free.
	 *   It is valid until the next add/remove operation.
	 */
	int (*get_children)(const flv_widget *self, flv_widget ***out_children);

	void  (*destroy)     (flv_widget *self);
} flv_widget_vtable;

struct flv_widget {
	flv_widget_type   type;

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
	flv_widget_event_fn on_content_change;
	flv_widget_event_fn on_click;

	void *on_focus_in_user;
	void *on_focus_out_user;
	void *on_content_change_user;
	void *on_click_user;

	/* --- Layout hints (used by parent containers) ------------- */
	flv_margin        margin;   /* outer margin (all four sides) default {0, 0, 0, 0} */
	flv_align         align;    /* alignment default FLV_ALIGN_LEFT */

	/* --- Click flash (generic, shared by every widget) --------- */
	uint64_t flash_until_ms;   /* 0 = no flash. */
	int      flash_sticky;     /* 1 = never expires (mouse held down). */
	int      is_flashing;      /* Cached: avoids flv_now_ms() in draw. */
};

/*
 * Mouse capture.
 *
 * The dispatcher implements implicit capture so that drag gestures work without each
 * widget having to defend itself against its siblings:
 *
 *    - If a widget returns 1 from its PRESS handler, it becomes a capture target.
 *
 *    - While a capture is in progress, MOVE/RELEASE/CLICK events are routed
 *      directly to the captured widget, bypassing the capture tree.
 *
 *    - The capture is released when the RELEASE or CLICK event is delivered to the
 *      captured widget, and also if the captured widget is destroyed.
 *
 * Net effect: a widget that "grabs" the mouse with PRESS is guaranteed to see all
 * MOVE events and the final RELEASE, regardless of the pointer's location. This is
 * what makes dragging the thumb of a scrollbar (or a future slider/splitter) work
 * without local patches.
 *
 *
 * Returning 1 from a PRESS event is therefore a compromise: the widget will receive
 * events up to the RELEASE event. Widgets that are only interested in the initial
 * click (a list row selected upon pressing) should return 0 and act on CLICK.
 *
 * Capture is global to the process and not thread-safe.
 */
flv_widget *flv_widget_mouse_capture(void);

/*
 * flv_widget_focus_path - Focus a specific descendant of `root`.
 *
 * Walks the tree from `root` down to `target`, focusing each
 * intermediate container in turn, and finishes with `target` focused.
 * On success every ancestor in the path has focused = 1 and its
 * focused_index points to the next step; siblings of the path are
 * un-focused. No-op if root == target.
 *
 * Uses each container's focus_child() vtable hook when available,
 * and falls back to flv_widget_set_focused(child, 1) when a level
 * does not implement it.
 *
 * Returns:
 *   1   target was found and focused
 *   0   target is NULL, root is NULL, target is not a descendant
 *       of root, or some level refused the focus
 *
 * This is the primitive behind flv_form_report_validity()'s
 * "focus the first invalid field" behavior, and it works for
 * arbitrary nesting depths (form -> layout -> sub-form -> ... ->
 * textbox), not just direct children.
 */
int flv_widget_focus_path(flv_widget *root, flv_widget *target);

/*
 * flv_widget_focus_direct_child - Focus one of a container's direct children.
 *
 * This is the primitive that focus_child() vtable hooks are typically
 * built on top of. It performs the bookkeeping that every index-based
 * container needs when it wants to make a specific child the focused
 * one:
 *
 *   1. Find `child` in children[0..nchildren).
 *   2. If found, un-focus children[*focused_index] (the previously
 *      focused sibling), unless that slot is the same one we are about
 *      to focus again.
 *   3. Store the new index in *focused_index.
 *   4. Call flv_widget_set_focused(child, 1), which fires the
 *      on_focus_in callback and, for containers, propagates focus
 *      to the child's first tab-stoppable descendant.
 *
 * Every step is idempotent: if `child` is already the focused one,
 * the function is a no-op from the caller's perspective (the
 * un-focus step is skipped, the assignment writes the same value,
 * and set_focused(1) short-circuits when already focused).
 *
 * Parameters:
 *   children       : The container's children array. Must not be NULL.
 *   nchildren      : Number of valid entries in `children`. Must be > 0.
 *   focused_index  : Pointer to the container's focused_index field.
 *                    The container MUST store the focused child's
 *                    index in an int at *focused_index for the helper
 *                    to keep it in sync. Passing NULL returns 0.
 *   child          : The child to focus. Must be one of children[].
 *
 * Returns:
 *   1   child was found and is now focused.
 *   0   arguments are invalid, or child is not in children[].
 *
 * Containers that need those extra behaviors should NOT call this
 * helper directly; they should call their own focus routine, which
 * in turn may or may not delegate here. flv_form_focus_child() is
 * an example: it delegates to flv_form_focus() for exactly this
 * reason.
 */
int flv_widget_focus_direct_child(flv_widget **children, int nchildren,
								  int *focused_index, flv_widget *child);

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
 *
 * Selection priority (flv_widget_get_state):
 *   disabled > pressed > focused > hover > normal
 */
static inline const flv_widget_state *flv_widget_get_state(const flv_widget *w)
{
	if (!w->enabled) return &w->theme.disabled;
	if (w->is_flashing) return &w->theme.active;
	if (w->focused) return &w->theme.focus;
	if (w->hovered) return &w->theme.hover;
	return &w->theme.normal;
}

/*
 * flv_widget_flash_start - Start a timed "pressed" flash.
 *
 * Duration in milliseconds. Recommended: 150 (matches the delay a
 * user perceives as "instant" while still being visible). The
 * widget renders with theme.active until the deadline, then
 * flv_widget_tick() clears it.
 */
static inline void flv_widget_flash_start(flv_widget *w, int duration_ms)
{
	if (!w || duration_ms <= 0) return;
	w->flash_until_ms = flv_now_ms() + (uint64_t)duration_ms;
	w->flash_sticky   = 0;
	w->is_flashing    = 1;
}

/*
 * flv_widget_flash_sticky - Start an indefinite flash.
 *
 * Used by widgets that hold the "pressed" state for as long as an
 * external condition lasts (e.g. the mouse button is held down).
 * Clear with flv_widget_flash_stop().
 */
static inline void flv_widget_flash_sticky(flv_widget *w)
{
	if (!w) return;
	w->flash_until_ms = UINT64_MAX;
	w->flash_sticky   = 1;
	w->is_flashing    = 1;
}

static inline void flv_widget_flash_stop(flv_widget *w)
{
	if (!w) return;
	w->flash_until_ms = 0;
	w->flash_sticky   = 0;
	w->is_flashing    = 0;
}

static inline int flv_widget_is_flashing(const flv_widget *w)
{
	return w ? w->is_flashing : 0;
}

/*
 * flv_widget_init_disabled_from_normal - Initialize theme.disabled to starting
 * from theme.normal with FLV_ATTR_DIM appended to the background and border.
 *
 * It's called from the constructor of each widget, once the default theme is
 * configured. The user can then override theme.disabled if they want a different
 * style (custom colors, a different border, etc.). If `theme.normal` is changed
 * later, this helper doesn't automatically synchronize `disabled`;
 */
static inline void flv_widget_init_disabled_from_normal(flv_widget *w)
{
	w->theme.disabled = w->theme.normal;
	w->theme.disabled.bg.attrs           |= FLV_ATTR_DIM;
	w->theme.disabled.border_color.attrs |= FLV_ATTR_DIM;
}

/*
 * flv_widget_state_equal - True if two states render identically.
 *
 * Uses the per-field equality helpers in attr.h and border.h.
 * This is the check flv_widget_emit_click() uses to decide
 * whether a click flash would actually be visible: if
 * theme.active and theme.normal are equal, the flash is a no-op
 * and is skipped.
 */
static inline int flv_widget_state_equal(const flv_widget_state *a,
										 const flv_widget_state *b)
{
	return flv_border_style_equal(a->border, b->border)
	&& flv_style_equal(a->border_color, b->border_color)
	&& flv_style_equal(a->bg, b->bg);
}

/* ---- Focus / enabled / events ---- */

static inline void flv_widget_set_focused(flv_widget *w, int focused)
{
	if (!w) return;
	focused = focused ? 1 : 0;
	if (w->focused == focused) return;
	w->focused = focused;

	if (focused)
	{
		if (w->on_focus_in) w->on_focus_in(w, w->on_focus_in_user);
		/* If this is a container, tell it to focus its first child */
		if (w->vt.focus_first) w->vt.focus_first(w);
	}
	else
	{
		/* Clear focus recursively */
		if (w->vt.focus_clear) w->vt.focus_clear(w);
		if (w->on_focus_out) w->on_focus_out(w, w->on_focus_out_user);
	}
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

static inline void flv_widget_emit_content_change(flv_widget *w)
{
	if (w && w->on_content_change)
		w->on_content_change(w, w->on_content_change_user);
}

/*
 * flv_widget_emit_click - Fire the click event and (optionally) flash.
 *
 * The click callback ALWAYS fires if assigned. The flash is an
 * independent visual side-effect and is skipped when theme.active
 * is visually identical to theme.normal:
 *
 *   - Widgets that want the "button press" look call
 *     flv_widget_init_pressed_from_normal() in their constructor
 *     (currently: button). The default pressed state is
 *     normal + REVERSE, which is visible, so the flash runs.
 *
 *   - Widgets that should not flash by default (textbox, text,
 *     list, form, layout, window) leave theme.active ==
 *     theme.normal. The check detects this and skips the flash.
 *     The click still fires; the widget just does not animate.
 *
 *   - Users can opt any widget in or out at runtime by assigning
 *     theme.active. Setting it equal to theme.normal disables the
 *     flash for that widget; setting it to a distinct style enables
 *     it with their own look (colors, border, etc.).
 *
 * The check costs a few integer comparisons per click. It is
 * cheaper than unconditionally calling flv_widget_flash_start()
 * (which does a clock read via flv_now_ms()) and then drawing a
 * flash that produces no visible difference.
 */
static inline void flv_widget_emit_click(flv_widget *w)
{
	if (!w) return;

	if (!flv_widget_state_equal(&w->theme.active, &w->theme.normal))
		flv_widget_flash_start(w, 150);

	if (w->on_click) w->on_click(w, w->on_click_user);
}

/*
 * flv_widget_add_event_listener - Subscribe a callback to a widget event.
 *
 * Equivalent to assigning the corresponding on_* and on_*_user
 * fields directly, but with a uniform API across all event kinds:
 *
 *     // These two are identical:
 *     btn->base.on_click      = my_handler;
 *     btn->base.on_click_user = my_ctx;
 *
 *     flv_widget_add_event_listener((flv_widget *)btn,
 *                                   FLV_EVENT_CLICK, my_handler, my_ctx);
 *
 * Only one listener per (widget, kind) is supported. Calling this
 * function twice for the same kind replaces the previous
 * subscription (last writer wins). Passing fn = NULL is equivalent
 * to flv_widget_remove_event_listener().
 *
 * This is a convenience wrapper. There is no hidden state: the
 * callback lives in the same on_* field that direct assignment
 * would touch, so the two styles compose freely. If you prefer
 * direct assignment, use it; there is no correctness penalty.
 *
 * The kind enum (flv_event_kind in event/event.h) enumerates the
 * available event types. Unknown kinds are ignored (safe no-op).
 */
static inline void flv_widget_add_event_listener(flv_widget *w,
												 flv_event_kind kind,
												 flv_widget_event_fn fn,
												 void *user)
{
	if (!w) return;

	switch (kind)
	{
		case FLV_EVENT_FOCUS_IN:
			w->on_focus_in      = fn;
			w->on_focus_in_user = user;
			break;

		case FLV_EVENT_FOCUS_OUT:
			w->on_focus_out      = fn;
			w->on_focus_out_user = user;
			break;

		case FLV_EVENT_CONTENT_CHANGE:
			w->on_content_change      = fn;
			w->on_content_change_user = user;
			break;

		case FLV_EVENT_CLICK:
			w->on_click      = fn;
			w->on_click_user = user;
			break;
	}
}

/*
 * flv_widget_remove_event_listener - Unsubscribe from a widget event.
 *
 * Equivalent to setting the corresponding on_* field to NULL.
 * Safe on NULL widgets and unknown kinds.
 */
static inline void flv_widget_remove_event_listener(flv_widget *w,
													flv_event_kind kind)
{
	flv_widget_add_event_listener(w, kind, NULL, NULL);
}

/*
 * flv_widget_has_listener - Test whether a widget has a listener
 * for the given event kind.
 *
 * Reads the corresponding on_* field directly, so it stays in sync
 * with both the facade and direct field assignment.
 */
static inline int flv_widget_has_listener(const flv_widget *w,
										  flv_event_kind kind)
{
	if (!w) return 0;

	switch (kind)
	{
		case FLV_EVENT_FOCUS_IN:       return w->on_focus_in       != NULL;
		case FLV_EVENT_FOCUS_OUT:      return w->on_focus_out      != NULL;
		case FLV_EVENT_CONTENT_CHANGE: return w->on_content_change != NULL;
		case FLV_EVENT_CLICK:          return w->on_click          != NULL;
	}
	return 0;
}

/* ---- Mouse handling ---- */
extern int flv_widget_handle_mouse(flv_widget *w, flv_mouse_event ev,
										  int x, int y);

static inline void flv_widget_destroy(flv_widget *w)
{
	if (!w) return;
	if (flv_widget_mouse_capture() == w)
		flv_widget_set_mouse_capture(NULL);
	if (w->vt.destroy) w->vt.destroy(w);
}

static inline flv_widget_type flv_widget_get_type(const flv_widget *w)
{
	return w ? w->type : FLV_WIDGET_TYPE_UNKNOWN;
}

static inline int flv_widget_get_children(const flv_widget *w,
										  flv_widget ***out_children)
{
	if (out_children) *out_children = NULL;
	if (w && w->vt.get_children)
		return w->vt.get_children(w, out_children);
	return 0;
}

/*
 * flv_find_mode - Controls the traversal of flv_widget_find_by_type.
 */
typedef enum {
	FLV_FIND_DIRECT  = 0,   /* direct children only          */
	FLV_FIND_RECURSE = 1    /* all descendants (like HTML's getElementsByTagName) */
} flv_find_mode;

/*
 * flv_widget_find_by_type - Find descendants of a given widget type.
 *
 * Matches only descendants, not `root` itself (same convention as
 * HTML's getElementsByTagName: the element calling the query is not
 * included in the result, even if it matches the type).
 *
 * `type == FLV_WIDGET_TYPE_ANY` matches every descendant.
 *
 * On success, `*out_array` points to a malloc()'d array of
 * flv_widget* with `retval` elements. The caller frees the array
 * with free(); the widgets themselves are owned by their parents.
 *
 * On failure (OOM, invalid args), returns -1 and sets *out_array
 * to NULL.
 *
 * Example:
 *     flv_widget **textboxes;
 *     int n = flv_widget_find_by_type((flv_widget *)form,
 *                                     FLV_WIDGET_TYPE_TEXTBOX,
 *                                     FLV_FIND_RECURSE,
 *                                     &textboxes);
 *     .....
 *     free(textboxes);
 */
int flv_widget_find_by_type(flv_widget *root, flv_widget_type type,
							flv_find_mode mode, flv_widget ***out_array);

/*
 * flv_widget_tick - Advance time-based visual state.
 *
 * Walks the widget tree from `root` and:
 *   1. Clears any non-sticky flash whose deadline has passed.
 *   2. Recurses into children via get_children.
 *
 * Returns 1 if any widget's visual state changed (needs redraw),
 * 0 otherwise. Call once per frame from the main loop:
 *
 *     while (flv_wait_event_timeout(&ev, 16))
 *         handle(&ev);
 *     if (flv_widget_tick((flv_widget *)win))
 *         redraw();
 *
 * Calling without a poll loop is harmless: flashes simply never
 * expire visually (they stay until the next event arrives, which
 * matches the pre-flash behavior of buttons).
 */
static inline int flv_widget_tick(flv_widget *root)
{
	if (!root) return 0;
	int changed = 0;

	/* Update this widget's flash state. */
	int was = root->is_flashing;
	if (root->flash_until_ms > 0)
	{
		if (root->flash_sticky || flv_now_ms() < root->flash_until_ms)
			root->is_flashing = 1;
		else
		{
			root->flash_until_ms = 0;
			root->is_flashing    = 0;
		}
	}
	else
	{
		root->is_flashing = 0;
	}
	if (was != root->is_flashing) changed = 1;

	/* Recurse. */
	flv_widget **children;
	int n = flv_widget_get_children(root, &children);
	for (int i = 0; i < n; i++)
		if (flv_widget_tick(children[i]))
			changed = 1;

	return changed;
}

#endif /* FLAVOR_WIDGET_H */
