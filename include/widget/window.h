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
 * (maximize and close), and zero or more children laid out by the
 * application (via their own rect fields or a layout widget).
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
 *   left at TUI_COLOR_DEFAULT:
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
 *   TUI_WINDOW_MIN_BUTTON_W cells wide. Below that, the title gets
 *   the full width and the buttons are omitted.
 *
 * Custom actions:
 *   tui_window_set_action() installs a callback that replaces the
 *   default behavior for a given button. Passing NULL restores the
 *   default behavior.
 *
 * Mouse:
 *   window_handle_mouse (registered in the vtable) processes:
 *     TUI_MOUSE_EVENT_MOVE    updates hover state for the buttons
 *     TUI_MOUSE_EVENT_CLICK   fires the action of the button under
 *                             (x, y), if any
 *
 *   Other events are forwarded to children so nested widgets (lists,
 *   forms, ...) receive mouse input as expected.
 */

typedef struct tui_window tui_window;

/*
 * tui_window_button - Identifies the two control buttons.
 */
typedef enum {
	TUI_WINDOW_BTN_MAXIMIZE,
	TUI_WINDOW_BTN_CLOSE
} tui_window_button;

/*
 * tui_window_action_fn - Callback invoked when a button is activated.
 *
 *   self : the window that owns the button
 *   user : the pointer registered via tui_window_set_action()
 */
typedef void (*tui_window_action_fn)(tui_window *self, void *user);

/*
 * tui_button_style - Normal and hover styles for a window button.
 *
 * Both fields may leave fg/bg at TUI_COLOR_DEFAULT to inherit from
 * the title bar (or border, in classic mode). Common patterns:
 *
 *   inherit + bold                : {DEFAULT, DEFAULT, BOLD}
 *   inherit + bold, hover invert  : normal BOLD, hover BOLD | REVERSE
 *   explicit red close button     : {15, 1, BOLD}, hover {15, 9, BOLD}
 */
typedef struct {
	tui_style normal;
	tui_style hover;
} tui_button_style;

struct tui_window {
	tui_widget   base;

	tui_border_style border;
	tui_style        border_style;
	tui_style        background_style;

	/* --- Title bar and text styles ------------------------------- */
	tui_style        title_bar_style;   /* bar background + fallback fg */
	tui_style        title_style;       /* overrides for the title text */

	/* --- Per-button styles --------------------------------------- */
	tui_button_style btn_maximize_style;
	tui_button_style btn_close_style;

	/* --- Content ------------------------------------------------- */
	char        *title;                 /* owned; NULL for no title     */
	tui_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;         /* -1 = no child focused        */

	/* --- Window state -------------------------------------------- */
	int          maximized;             /* rect swapped with screen_rect */
	int          closed;                /* hidden; caller may free      */
	int          hide_top_line;         /* modern title bar layout      */
	tui_rect     saved_rect;            /* rect before maximize         */
	tui_rect     screen_rect;           /* target for maximize          */

	/* --- Hover state --------------------------------------------- */
	int          hovered_button;        /* TUI_WINDOW_BTN_* or -1       */

	/* --- Per-button actions -------------------------------------- */
	tui_window_action_fn on_maximize;
	tui_window_action_fn on_close;
	void                *on_maximize_user;
	void                *on_close_user;
};

/*
 * tui_window_new - Allocate an empty window.
 * Returns NULL on OOM. Release with tui_widget_destroy().
 */
tui_window *tui_window_new(void);

/*
 * tui_window_set_border - Configure the frame and title.
 * `style` is copied by value; `title` is copied into an owned string
 * (may be NULL to clear).
 */
void tui_window_set_border(tui_window *w,
						   tui_border_style style,
						   tui_style border_color,
						   const char *title);

/*
 * tui_window_set_background - Fill style for the interior.
 * Pass tui_style_default() to inherit from the terminal.
 */
void tui_window_set_background(tui_window *w, tui_style bg);

/*
 * tui_window_set_title_bar_style - Background (and fallback fg) of
 *                                  the title bar row.
 *
 * Only takes visible effect when hide_top_line = 1. In classic mode
 * the top row is a border, so this style is unused.
 */
void tui_window_set_title_bar_style(tui_window *w, tui_style s);

/*
 * tui_window_set_button_style - Per-button normal and hover styles.
 *
 * Passing tui_style_default() for either field resets that state to
 * the default: inherit from title bar / border with BOLD.
 */
void tui_window_set_button_style(tui_window *w, tui_window_button btn,
								 tui_style normal, tui_style hover);

/*
 * tui_window_add_child - Append a child widget.
 *
 * The window does not take ownership of the child. The caller must
 * destroy each child separately (or before destroying the window).
 * Returns FLV_OK, FLV_INVALID_ARG, or FLV_NO_MEMORY.
 */
flavor_error tui_window_add_child(tui_window *w, tui_widget *child);

/*
 * tui_window_content_rect - The interior rect (border subtracted).
 * Children positioned manually should use this as their reference.
 */
tui_rect tui_window_content_rect(const tui_window *w);

/*
 * tui_window_set_screen_rect - Tell the window the full screen size.
 *
 * Required for the maximize button: without it, MAXIMIZE does nothing
 * (the toggle is silently ignored). Call once after creating the
 * window and again whenever the terminal is resized.
 */
void tui_window_set_screen_rect(tui_window *w, tui_rect screen);

/*
 * tui_window_set_hide_top_line - Toggle the modern title bar layout.
 *
 *   0 (default) : corners and horizontal line on the top row
 *   1           : solid title bar, no top border characters
 */
void tui_window_set_hide_top_line(tui_window *w, int hide);

/*
 * tui_window_set_action - Install a custom handler for a button.
 * Passing NULL restores the built-in behavior.
 */
void tui_window_set_action(tui_window *w, tui_window_button btn,
						   tui_window_action_fn fn, void *user);

/*
 * tui_window_activate_button - Fire a button's action programmatically.
 *
 * Runs the custom handler if one is installed; otherwise applies the
 * default behavior described in the header comment. Safe with NULL.
 */
void tui_window_activate_button(tui_window *w, tui_window_button btn);

/* State queries. Safe with NULL. */
int tui_window_is_maximized(const tui_window *w);
int tui_window_is_closed(const tui_window *w);

#endif /* FLAVOR_WINDOW_H */
