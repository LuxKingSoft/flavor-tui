#ifndef TUI_WINDOW_H
#define TUI_WINDOW_H

#include "core/error.h"
#include "border.h"
#include "widget.h"

/*
 * tui/window.h - Framed container with configurable title bar.
 *
 * Layouts:
 *   hide_top_line = 0 (classic)
 *     The top row is a border line; the title and buttons overdraw it.
 *
 *   hide_top_line = 1 (modern)
 *     The top row is a solid title bar. The title and buttons sit on
 *     it with title_bar_style.bg as background. This is the layout
 *     where title_bar_style, per-button styles and hover make sense.
 *
 * Colours:
 *   title_bar_style.fg -> title text and default button text
 *   title_bar_style.bg -> title bar background (and default button bg)
 *
 *   title_style        -> overrides for the title text only
 *   btn_maximize_style -> {normal, hover} for the maximize button
 *   btn_close_style    -> {normal, hover} for the close button
 *
 *   In any of the above, a field set to TUI_COLOR_DEFAULT inherits
 *   from title_bar_style when hide_top_line = 1, and is left as-is
 *   (terminal default) when hide_top_line = 0.
 *
 / **
 * Buttons:
 *   [ □ ]  maximize / restore (swap rect with screen_rect)
 *   [ ✕ ]  close             (hide the whole window)
 *
 *   Each button occupies three cells: one padding cell on each side
 *   of the glyph. This gives it the visual weight of a small framed
 *   control instead of a bare symbol, and enlarges the click target.
 *   The whole three-cell block reacts to hover as a single unit.
 *
 *   Each button can be overridden with a custom callback via
 *   tui_window_set_action(). When the callback is NULL (default),
 *   the built-in behaviour above applies.
 *
 * Mouse:
 *   tui_window_handle_mouse() reacts to two events:
 *
 *     TUI_MOUSE_EVENT_MOVE   updates which button is hovered. Pass
 *                            every motion event, even when the
 *                            coordinates fall outside the window;
 *                            that is how hover is cleared when the
 *                            pointer leaves.
 *
 *     TUI_MOUSE_EVENT_CLICK  fires the action of the button under
 *                            (x, y), if any. Ignored when the click
 *                            does not land on a button.
 *
 *   The demo wires this to ncurses' KEY_MOUSE + getmouse(). See the
 *   tui_demo.c file for the one-time mousemask() setup.
 */

typedef struct tui_window tui_window;

typedef enum {
	TUI_WINDOW_BTN_MAXIMIZE,
	TUI_WINDOW_BTN_CLOSE
} tui_window_button;

typedef void (*tui_window_action_fn)(tui_window *self, void *user);

/*
 * tui_button_style - Normal and hover styles for a window button.
 *
 * Both fields may leave fg/bg at TUI_COLOR_DEFAULT to inherit from
 * the surrounding title bar or border. Common patterns:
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

	/* --- Title bar and text styles ------------------------------ */
	tui_style        title_bar_style;   /* bar bg, fallback fg        */
	tui_style        title_style;       /* overrides for title text   */

	/* --- Per-button styles -------------------------------------- */
	tui_button_style btn_maximize_style;
	tui_button_style btn_close_style;

	/* --- Content ------------------------------------------------ */
	char        *title;                 /* owned; NULL for no title   */
	tui_widget **children;
	int          nchildren;
	int          cap;
	int          focused_index;         /* -1 = none                  */

	/* --- Window state ------------------------------------------- */
	int          maximized;
	int          closed;
	int          hide_top_line;
	tui_rect     saved_rect;
	tui_rect     screen_rect;

	/* --- Hover state -------------------------------------------- */
	int          hovered_button;        /* TUI_WINDOW_BTN_* or -1     */

	/* --- Per-button actions ------------------------------------- */
	tui_window_action_fn on_maximize;
	tui_window_action_fn on_close;
	void                *on_maximize_user;
	void                *on_close_user;
};

tui_window *tui_window_new(void);

void tui_window_set_border(tui_window *w,
						   tui_border_style style,
						   tui_style border_color,
						   const char *title);

void tui_window_set_background(tui_window *w, tui_style bg);

/*
 * tui_window_set_title_bar_style - Background (and fallback fg) of
 *                                  the title bar row.
 *
 * Only takes visible effect when hide_top_line = 1. In classic mode
 * the top row is a border, not a title bar, so this style is unused.
 */
void tui_window_set_title_bar_style(tui_window *w, tui_style s);

/*
 * tui_window_set_button_style - Per-button normal and hover styles.
 *
 * Passing tui_style_default() for either resets that state to
 * "inherit from title bar / border with BOLD". To reset both at once,
 * pass the following for normal and hover respectively:
 *
 *   normal : {DEFAULT, DEFAULT, TUI_ATTR_BOLD}
 *   hover  : {DEFAULT, DEFAULT, TUI_ATTR_BOLD | TUI_ATTR_REVERSE}
 */
void tui_window_set_button_style(tui_window *w, tui_window_button btn,
								 tui_style normal, tui_style hover);

flavor_error tui_window_add_child(tui_window *w, tui_widget *child);

tui_rect tui_window_content_rect(const tui_window *w);

void tui_window_set_screen_rect(tui_window *w, tui_rect screen);

void tui_window_set_hide_top_line(tui_window *w, int hide);

void tui_window_set_action(tui_window *w, tui_window_button btn,
						   tui_window_action_fn fn, void *user);

void tui_window_activate_button(tui_window *w, tui_window_button btn);

/*
 * tui_window_handle_mouse - Route a mouse event to the window.
 *
 * Returns 1 if a redraw is needed (hover changed, or a button was
 * activated), 0 otherwise. Always call this for MOVE events, even
 * when (x, y) is outside the window; that is how hover is cleared
 * when the pointer moves away.
 */
//int tui_window_handle_mouse(tui_window *w, tui_mouse_event ev,
//							int x, int y);

int tui_window_is_maximized(const tui_window *w);
int tui_window_is_closed(const tui_window *w);

#endif /* TUI_WINDOW_H */
