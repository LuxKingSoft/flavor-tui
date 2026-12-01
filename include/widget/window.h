#ifndef FLAVOR_WINDOW_H
#define FLAVOR_WINDOW_H

#include "core/error.h"
#include "border.h"
#include "widget.h"

/*
 * widget/window.h - Framed container with configurable title bar.
 *
 * A window is the top-level container. It draws a border (optional),
 * a title bar (optional, on the top row), two control buttons
 * (maximize and close), and exactly one child that fills the
 * content rect. The child must be a container (form, layout, or
 * another window); see flv_window_add_child() for details.
 *
 * Layouts:
 *   hide_top_line = 0 (classic)
 *     The top row is a border line; the title and buttons overdraw it.
 *
 *   hide_top_line = 1 (modern)
 *     The top row is a solid title bar. No border characters are
 *     drawn on this row; the bar fills edge to edge with
 *     title_bar_style.bg. The vertical borders start at row 1, so
 *     there is no visual discontinuity.
 *
 * Style inheritance:
 *   Widgets inherit fg/bg from their surroundings when a field is
 *   left at FLV_COLOR_DEFAULT:
 *     - hide_top_line = 1: inherit from title_bar_style
 *     - hide_top_line = 0: inherit from border_style
 *
 *   This applies to title_style, btn_maximize_style, btn_close_style,
 *   and the margins between the title and the buttons. Explicit
 *   colors always win over inheritance.
 *
 * Buttons:
 *   [ □ / ▣ ]  maximize / restore (swap rect with screen_rect)
 *   [ ✕ ]      close             (hide the whole window)
 *
 *   Each button is three cells wide (padding, glyph, padding). The
 *   whole three-cell block is clickable and participates in hover as
 *   a single unit, so the user does not need pixel-perfect aim.
 *
 *   Buttons appear only when the window is at least
 *   FLV_WINDOW_MIN_BUTTON_W cells wide. Below that, the title gets
 *   the full width and the buttons are omitted.
 *
 * Custom actions:
 *   flv_window_set_action() installs a callback that replaces the
 *   default behavior for a given button. Passing NULL restores the
 *   default behavior.
 *
 * Mouse:
 *   window_handle_mouse (registered in the vtable) processes:
 *     FLV_MOUSE_EVENT_MOVE    updates hover state for the buttons
 *     FLV_MOUSE_EVENT_CLICK   fires the action of the button under
 *                             (x, y), if any
 *
 *   Other events are forwarded to children so nested widgets (lists,
 *   forms, ...) receive mouse input as expected.
 */

typedef struct flv_window flv_window;

/*
 * flv_window_button - Identifies the two control buttons.
 */
typedef enum {
	FLV_WINDOW_BTN_MAXIMIZE,
	FLV_WINDOW_BTN_CLOSE
} flv_window_button;

/*
 * flv_window_action_fn - Callback invoked when a button is activated.
 *
 *   self : the window that owns the button
 *   user : the pointer registered via flv_window_set_action()
 */
typedef void (*flv_window_action_fn)(flv_window *self, void *user);

/*
 * flv_button_style - Normal and hover styles for a window button.
 *
 * Both fields may leave fg/bg at FLV_COLOR_DEFAULT to inherit from
 * the title bar (or border, in classic mode). Common patterns:
 *
 *   inherit + bold                : {DEFAULT, DEFAULT, BOLD}
 *   inherit + bold, hover invert  : normal BOLD, hover BOLD | REVERSE
 *   explicit red close button     : {15, 1, BOLD}, hover {15, 9, BOLD}
 */
typedef struct {
	flv_style normal;
	flv_style hover;
} flv_button_style;

struct flv_window {
	flv_widget   base;

	flv_border_style border;
	flv_style        border_style;
	flv_style        background_style;

	/* --- Title bar and text styles ------------------------------- */
	flv_style        title_bar_style;   /* bar background + fallback fg */
	flv_style        title_style;       /* overrides for the title text */

	/* --- Per-button styles --------------------------------------- */
	flv_button_style btn_maximize_style;
	flv_button_style btn_close_style;

	/* --- Content ------------------------------------------------- */
	char        *title;                 /* owned; NULL for no title     */
	flv_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;         /* -1 = no child focused        */

	/* --- Window state -------------------------------------------- */
	int          maximized;             /* rect swapped with screen_rect */
	int          closed;                /* hidden; caller may free      */
	int          hide_top_line;         /* modern title bar layout      */
	flv_rect     saved_rect;            /* rect before maximize         */
	flv_rect     screen_rect;           /* target for maximize          */

	/* --- Hover state --------------------------------------------- */
	int          hovered_button;        /* FLV_WINDOW_BTN_* or -1       */

	/* --- Per-button actions -------------------------------------- */
	flv_window_action_fn on_maximize;
	flv_window_action_fn on_close;
	void                *on_maximize_user;
	void                *on_close_user;
};

/*
 * flv_window_new - Allocate an empty window.
 * Returns NULL on OOM. Release with flv_widget_destroy().
 */
flv_window *flv_window_new(void);

/*
 * flv_window_set_border - Configure the frame and title.
 * `style` is copied by value; `title` is copied into an owned string
 * (may be NULL to clear).
 */
void flv_window_set_border(flv_window *w,
						   flv_border_style style,
						   flv_style border_color,
						   const char *title);

/*
 * flv_window_set_background - Fill style for the interior.
 * Pass flv_style_default() to inherit from the terminal.
 */
void flv_window_set_background(flv_window *w, flv_style bg);

/*
 * flv_window_set_title_bar_style - Background (and fallback fg) of
 *                                  the title bar row.
 *
 * Only takes visible effect when hide_top_line = 1. In classic mode
 * the top row is a border, so this style is unused.
 */
void flv_window_set_title_bar_style(flv_window *w, flv_style s);

/*
 * flv_window_set_button_style - Per-button normal and hover styles.
 *
 * Passing flv_style_default() for either field resets that state to
 * the default: inherit from title bar / border with BOLD.
 */
void flv_window_set_button_style(flv_window *w, flv_window_button btn,
								 flv_style normal, flv_style hover);

/*
 * flv_window_add_child - Set the window's single child.
 *
 * The window hosts exactly one widget, which must be a container
 * (form, layout, or another window). A leaf widget (button, text,
 * textbox, list, scrollbar) is rejected because the window does
 * not implement a layout for multiple children: each child would
 * overlap the others in the same content rect.
 *
 * The window does not take ownership of the child; the caller
 * must destroy it separately (or before destroying the window).
 *
 * Returns:
 *   FLV_OK          child set
 *   FLV_INVALID_ARG w or child is NULL, a child already exists,
 *                   or child is not a container
 *   FLV_NO_MEMORY   internal allocation failed
 */
flv_error flv_window_add_child(flv_window *w, flv_widget *child);

/*
 * flv_window_content_rect - The interior rect (border subtracted).
 * Children positioned manually should use this as their reference.
 */
flv_rect flv_window_content_rect(const flv_window *w);

/*
 * flv_window_set_screen_rect - Tell the window the full screen size.
 *
 * Required for the maximize button: without it, MAXIMIZE does nothing
 * (the toggle is silently ignored). Call once after creating the
 * window and again whenever the terminal is resized.
 */
void flv_window_set_screen_rect(flv_window *w, flv_rect screen);

/*
 * flv_window_set_hide_top_line - Toggle the modern title bar layout.
 *
 *   0 (default) : corners and horizontal line on the top row
 *   1           : solid title bar, no top border characters
 */
void flv_window_set_hide_top_line(flv_window *w, int hide);

/*
 * flv_window_set_action - Install a custom handler for a button.
 * Passing NULL restores the built-in behavior.
 */
void flv_window_set_action(flv_window *w, flv_window_button btn,
						   flv_window_action_fn fn, void *user);

/*
 * flv_window_activate_button - Fire a button's action programmatically.
 *
 * Runs the custom handler if one is installed; otherwise applies the
 * default behavior described in the header comment. Safe with NULL.
 */
void flv_window_activate_button(flv_window *w, flv_window_button btn);

/* State queries. Safe with NULL. */
int flv_window_is_maximized(const flv_window *w);
int flv_window_is_closed(const flv_window *w);

#endif /* FLAVOR_WINDOW_H */
