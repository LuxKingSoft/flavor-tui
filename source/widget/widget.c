#include <stdio.h>
#include "widget/widget.h"
#include "event/keys.h"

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
	.focus_next      = FLV_KEY_TAB,
	.focus_prev      = FLV_KEY_SHIFT_TAB,   /* 0x100A, same as 0401 */
	.focus_up        = FLV_KEY_UP,
	.focus_down      = FLV_KEY_DOWN,
	.focus_page_up   = FLV_KEY_PAGE_UP,
	.focus_page_down = FLV_KEY_PAGE_DOWN,
	.focus_first     = FLV_KEY_HOME,
	.focus_last      = FLV_KEY_END,
	.click           = FLV_KEY_ENTER,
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

int flv_widget_handle_mouse(flv_widget *w, flv_mouse_event ev,
							int x, int y)
{
	if (!w) return 0;

	flv_widget *cap = flv_widget_mouse_capture();
	if (cap && !cap->enabled)
	{
		flv_widget_set_mouse_capture(NULL);
		cap = NULL;
	}

	if (cap && ev != FLV_MOUSE_EVENT_PRESS)
	{
		int r = cap->vt.handle_mouse ? cap->vt.handle_mouse(cap, ev, x, y) : 0;

		if (ev == FLV_MOUSE_EVENT_CLICK && cap->on_click &&
			flv_rect_contains(cap->rect, x, y))
		{
			flv_widget_emit_click(cap);
			r = 1;
		}

		if (ev == FLV_MOUSE_EVENT_RELEASE || ev == FLV_MOUSE_EVENT_CLICK)
			flv_widget_set_mouse_capture(NULL);
		return r;
	}

	if (!w->enabled) return 0;

	int r = w->vt.handle_mouse ? w->vt.handle_mouse(w, ev, x, y) : 0;

	if (ev == FLV_MOUSE_EVENT_CLICK && w->on_click &&
		flv_rect_contains(w->rect, x, y))
	{
		flv_widget_emit_click(w);
		r = 1;
	}

	if (ev == FLV_MOUSE_EVENT_PRESS && r && !flv_widget_mouse_capture())
		flv_widget_set_mouse_capture(w);

	return r;
}

static int find_collect(flv_widget *w, flv_widget_type type,
						flv_widget ***array, int *count, int *cap)
{
	if (type == FLV_WIDGET_TYPE_ANY || w->type == type)
	{
		if (*count >= *cap)
		{
			int ncap = *cap ? *cap * 2 : 8;
			flv_widget **tmp = realloc(*array,
									   (size_t)ncap * sizeof(flv_widget *));
			if (!tmp) return -1;
			*array = tmp;
			*cap = ncap;
		}
		(*array)[(*count)++] = w;
	}
	return 0;
}

static int find_walk(flv_widget *w, flv_widget_type type, flv_find_mode mode,
					 flv_widget ***array, int *count, int *cap)
{
	flv_widget **children;
	int n = flv_widget_get_children(w, &children);
	for (int i = 0; i < n; i++)
	{
		flv_widget *c = children[i];
		if (find_collect(c, type, array, count, cap) < 0) return -1;
		if (mode == FLV_FIND_RECURSE)
		{
			if (find_walk(c, type, mode, array, count, cap) < 0) return -1;
		}
	}
	return 0;
}

int flv_widget_find_by_type(flv_widget *root, flv_widget_type type,
							flv_find_mode mode, flv_widget ***out_array)
{
	if (!root || !out_array) return -1;
	*out_array = NULL;
	int count = 0, cap = 0;
	if (find_walk(root, type, mode, out_array, &count, &cap) < 0)
	{
		free(*out_array);
		*out_array = NULL;
		return -1;
	}
	return count;
}

/*
 * collect_path - Fill `path` with the chain of widgets from `node`
 *                down to `target`, inclusive.
 *
 * Returns 1 if target was found, 0 otherwise. On success *out_len
 * is the number of widgets in the path (root at index 0, target at
 * index *out_len - 1).
 */
static int collect_path(flv_widget *node, flv_widget *target,
						flv_widget **path, int *out_len, int max)
{
	if (*out_len >= max) return 0;

	path[*out_len] = node;
	(*out_len)++;

	if (node == target) return 1;

	flv_widget **children;
	int n = flv_widget_get_children(node, &children);
	for (int i = 0; i < n; i++)
	{
		if (collect_path(children[i], target, path, out_len, max))
			return 1;
	}

	(*out_len)--;
	return 0;
}

/*
 * flv_widget_focus_direct_child - See widget/widget.h for the contract.
 *
 * Implementation notes:
 *
 *   The loop is O(n) because containers keep their children in plain
 *   arrays with no auxiliary index. In practice n is small (a form
 *   rarely has more than a dozen fields, a layout rarely more than a
 *   handful), so the cost is negligible.
 *
 *   The bounds check on *focused_index tolerates a stale or
 *   uninitialized value: -1 at construction time, or an index that
 *   became stale after remove_child. We refuse to un-focus an
 *   out-of-range slot; dereferencing it would be a use-after-free or
 *   an out-of-bounds read. The container is expected to keep
 *   *focused_index coherent with respect to add/remove; this helper
 *   only guards against transient inconsistencies during focus
 *   transitions.
 *
 *   The early-return on invalid arguments is defensive: focus_child()
 *   hooks receive the child from the vtable dispatcher, which already
 *   validated types, but a user-defined container could call this
 *   directly with bad arguments. Better to return 0 than to crash.
 */
int flv_widget_focus_direct_child(flv_widget **children, int nchildren,
								  int *focused_index, flv_widget *child)
{
	if (!children || !focused_index || !child || nchildren <= 0)
		return 0;

	for (int i = 0; i < nchildren; i++)
	{
		if (children[i] != child)
			continue;

		/*
		 * Un-focus the previously focused sibling, if any, so two
		 * children of the same container are never focused at once.
		 * prev != i skips the case where the target is already the
		 * focused child: set_focused(child, 1) below is a no-op then,
		 * and we do not want to un-focus and immediately re-focus it.
		 */
		int prev = *focused_index;
		if (prev >= 0 && prev < nchildren && prev != i)
			flv_widget_set_focused(children[prev], 0);

		*focused_index = i;
		flv_widget_set_focused(child, 1);
		return 1;
	}
	return 0;
}

int flv_widget_focus_path(flv_widget *root, flv_widget *target)
{
	if (!root || !target) return 0;
	if (root == target) return 1;

	/*
	 * Depth cap. The toolkit's typical nesting is form > layout >
	 * widget (depth 3-4). 64 is absurdly generous and keeps the
	 * stack frame small (64 pointers = 512 bytes on 64-bit).
	 * If a user ever builds deeper trees, they can call
	 * flv_widget_set_focused() manually on the chain instead.
	 */
	flv_widget *path[64];
	int len = 0;
	if (!collect_path(root, target, path, &len, 64))
		return 0;

	/*
	 * Walk from the top of the path downward. Skip path[0] (root)
	 * because the caller presumably already focused root; we only
	 * need to route focus from root to target.
	 *
	 * At each step, ask the parent to focus the specific child in
	 * the path, not its focus_first() child.
	 */
	for (int i = 1; i < len; i++)
	{
		flv_widget *parent = path[i - 1];
		flv_widget *child  = path[i];

		if (parent->vt.focus_child)
		{
			if (!parent->vt.focus_child(parent, child))
				return 0;
		}
		else
		{
			/*
			 * Container without focus_child: fall back to direct
			 * set_focused. The child gets focus but the parent's
			 * focused_index may be stale. Acceptable because:
			 *   - the focus is visually correct;
			 *   - the next Tab press recomputes the index from the
			 *     children's focused flags.
			 */
			flv_widget_set_focused(child, 1);
		}
	}
	return 1;
}
