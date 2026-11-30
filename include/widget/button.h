#ifndef FLAVOR_BUTTON_H
#define FLAVOR_BUTTON_H

#include "widget.h"
#include "border.h"

/*
 * widget/button.h - Interactive push button.
 *
 * A button draws a label (centered by default), an optional border,
 * and visual states: normal, hover (focused or mouse over), and
 * pressed (mouse held down).
 *
 * Activation:
 *   - Keyboard: Enter, Space. Requires focus.
 *   - Mouse: PRESS inside sets the pressed state; RELEASE inside
 *            clears it; CLICK fires `base.on_click`.
 *   - Slide off to cancel: releasing outside the button cancels
 *     the click (CLICK is not delivered because the pointer is not
 *     inside the rect).
 *
 * Events:
 *   The button does not define its own click callback. It uses the
 *   generic widget event `base.on_click` / `base.on_click_user`
 *   (flv_widget_event_fn), the same one every widget exposes. That
 *   keeps a single callback model across the toolkit and lets a
 *   button be re-bound at runtime like any other widget:
 *
 *     btn->base.on_click      = my_handler;
 *     btn->base.on_click_user = my_context;
 *
 *   The callback is invoked with `self` = the flv_widget* of the
 *   button, so callers cast it back to flv_button* if they need
 *   label-specific data.
 *
 * Styling:
 *   The button uses the universal widget theme (base.theme) for its
 *   normal, hover, and focused states (borders, colors, backgrounds).
 *   The "pressed" state is button-specific and stored locally.
 *   Configure the theme directly via btn->base.theme.
 */

#include <stdint.h>

typedef struct {
	flv_widget base;
	char      *label;           /* owned */

	flv_style  style_busy;      /* Local style for user-controlled busy state */

	int        is_busy;         /* 1 while the app is processing */
} flv_button;

/*
 * flv_button_new - Allocate a button with the given label.
 * The label is copied; the caller may free the original.
 *
 * `on_click` and `user` are stored in base.on_click and
 * base.on_click_user respectively. Either may be NULL.
 *
 * Returns NULL on OOM.
 */
flv_button *flv_button_new(const char *label,
						   flv_widget_event_fn on_click,
						   void *user);

/*
 * flv_button_set_size - Explicit width and height in cells.
 * Ignored by layout containers that override size themselves.
 */
void flv_button_set_size(flv_button *b, int w, int h);

/*
 * flv_button_set_busy - Enter or leave a user-controlled "busy" state.
 *
 * While busy:
 *   - The widget draws with `style_busy` instead of the normal theme.
 *   - All keyboard activation is swallowed (handle_key returns 1 without
 *     firing on_click).
 *   - All mouse activation is swallowed (handle_mouse returns 0 without
 *     firing on_click).
 *
 * The busy state is entirely controlled by the application. The button
 * does not start or stop it automatically. This is the recommended pattern
 * for submit buttons that launch a long operation:
 *
 *     static void on_submit(flv_widget *self, void *user)
 *     {
 *         flv_button *btn = (flv_button *)self;
 *         if (flv_button_is_busy(btn)) return;   // defensive
 *         flv_button_set_busy(btn, 1);
 *         start_async_operation(btn);
 *     }
 *
 *     // Later, when the async operation completes:
 *     flv_button_set_busy(btn, 0);
 *
 * The keyboard and mouse cannot clear the busy state; only the
 * application can. This is what prevents Enter auto-repeat from
 * triggering 30 submissions per second while a request is in flight.
 */
void flv_button_set_busy(flv_button *b, int busy);

/*
 * flv_button_is_busy - Query the current busy state.
 */
int flv_button_is_busy(const flv_button *b);

/*
 * flv_button_set_busy_style - Override the visual style used while busy.
 *
 * Default: DIM on top of the normal theme (looks disabled).
 * Passing flv_style_default() restores the default.
 */
void flv_button_set_busy_style(flv_button *b, flv_style s);

/*
 * flv_button_tick - Advance the button's time-based state.
 *
 * Must be called periodically from the application's main loop,
 * ideally every ~16 ms (60 Hz). Returns 1 if the widget's visual
 * state changed and a redraw is needed, 0 otherwise.
 *
 * Current time-based state: the keyboard activation flash. When
 * the user activates the button via Enter/Space, is_pressing is
 * set for 150 ms so the user sees a visual feedback, then cleared
 * automatically by this function. Mouse presses are NOT affected:
 * they use the terminal's PRESS/RELEASE events and clear
 * is_pressing when the mouse is released, without any timer.
 *
 * Calling this without a poll loop (e.g. a purely event-driven
 * app) is harmless: it just never clears the flash until the next
 * event arrives, which is exactly the pre-tick behavior.
 */
int flv_button_tick(flv_button *b);

/*
 * flv_button_set_label - Replace the button label.
 *
 * The string is copied; the caller keeps ownership of the original.
 * Useful for the busy state ("Login" -> "Logging..." -> "Login").
 */
void flv_button_set_label(flv_button *b, const char *label);

#endif /* FLAVOR_BUTTON_H */
