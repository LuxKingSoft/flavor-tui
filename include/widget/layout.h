#ifndef FLAVOR_LAYOUT_H
#define FLAVOR_LAYOUT_H

#include "core/error.h"
#include "widget.h"

/*
 * widget/layout.h - Simple vertical or horizontal layout container.
 *
 * A layout divides its rect evenly among its children, applying a
 * uniform outer margin and inter-child spacing. It does not scroll,
 * clip beyond the parent rect, or handle overflow: if the children
 * do not fit, they are simply truncated to the available space.
 *
 * Intended use:
 *   Layouts are the simplest way to compose multiple widgets without
 *   hardcoding positions. They are a poor fit for dashboards with
 *   widgets of different weights; for those, position children
 *   manually (or wrap them in additional layout containers).
 *
 * Focus:
 *   The layout is focusable. Tab and Shift-Tab cycle through its
 *   children. Other keys are forwarded to the focused child. Clicking
 *   on a child gives it focus.
 */

typedef enum {
	TUI_LAYOUT_VERTICAL,
	TUI_LAYOUT_HORIZONTAL
} tui_layout_dir;

typedef struct tui_layout {
	tui_widget     base;
	tui_layout_dir dir;

	tui_widget   **children;
	int            nchildren;
	int            cap;

	int            margin;        /* outer margin (all four sides) */
	int            spacing;       /* gap between consecutive children */
	int            focused_index;
} tui_layout;

/*
 * tui_layout_new - Allocate an empty layout with the given direction.
 * Returns NULL on OOM.
 */
tui_layout *tui_layout_new(tui_layout_dir dir);

/*
 * tui_layout_add - Append a child widget.
 * Does not take ownership. Returns FLV_OK, FLV_INVALID_ARG, or
 * FLV_NO_MEMORY. The first child added receives focus automatically.
 */
flavor_error tui_layout_add(tui_layout *l, tui_widget *child);

/*
 * tui_layout_config - Set the outer margin and inter-child spacing.
 * Both are in cells. Zero is valid (no margin, no spacing).
 */
void tui_layout_config(tui_layout *l, int margin, int spacing);

#endif /* FLAVOR_LAYOUT_H */
