#ifndef FLAVOR_CORE_FLV_H
#define FLAVOR_CORE_FLV_H

#include <stdbool.h>
#include "canvas.h"
#include "event/event.h"
#include "event/keys.h"

/*
 * core/flv.h - Main entry point for the flavorcurses toolkit.
 *
 * This header exposes the lifecycle and rendering functions.
 */

/*
 * flv_init - Initialize the terminal, enable raw mode, and mouse.
 */
bool flv_init(void);

/*
 * flv_shutdown - Restore the terminal to its original state.
 */
void flv_shutdown(void);

/*
 * flv_get_size - Retrieve the current terminal dimensions.
 * Use these values to create your canvas.
 */
void flv_get_size(int *width, int *height);

/*
 * flv_render - Draw the canvas buffer to the physical screen.
 * Call this once per frame after drawing all widgets.
 */
void flv_render(flv_canvas *c);

/*
 * flv_wait_event - Block until an input event occurs.
 * If you need a non-blocking function, you should use flv_wait_event_timeout.
 */
void flv_wait_event(flv_event *ev);

/*
 * flv_wait_event_timeout - Wait for an event with a timeout.
 *
 * Behaves like flv_wait_event() when an event arrives before
 * `timeout_ms` milliseconds elapse. Otherwise returns false
 * immediately and sets ev->type to FLV_EV_NONE.
 *
 * Used by event loops that need to advance time-based widget
 * state (button flash, future animations) without a real event:
 *
 *     while (running) {
 *         while (flv_wait_event_timeout(&ev, 16)) handle(&ev);
 *         if (flv_button_tick(btn)) redraw();
 *     }
 *
 * `timeout_ms == 0` is a pure non-blocking poll: returns
 * immediately with ev->type = FLV_EV_NONE if no event is pending.
 *
 * Returns true if ev was filled with an event, false on timeout.
 */
bool flv_wait_event_timeout(flv_event *ev, int timeout_ms);

/*
 * flv_color_depth - Supported color capabilities of the terminal.
 */
typedef enum {
    FLV_COLOR_DEPTH_NONE = 0,      /* No colors (dumb terminal, NO_COLOR set) */
    FLV_COLOR_DEPTH_16,            /* Standard ANSI 16 colors                 */
    FLV_COLOR_DEPTH_256,           /* Extended 256-color palette              */
    FLV_COLOR_DEPTH_TRUECOLOR      /* 24-bit RGB (16.7 million colors)        */
} flv_color_depth;

/*
 * flv_get_color_depth - Query the terminal's color capabilities.
 * Returns the detected color depth after flv_init() is called.
 */
flv_color_depth flv_get_color_depth(void);

/*
 * flv_supports_color - Returns true if the terminal supports any color.
 */
bool flv_supports_color(void);

/*
 * flv_supports_truecolor - Returns true if 24-bit RGB is supported.
 */
bool flv_supports_truecolor(void);

/*
 * flv_supports-utf8 - Returns true if UTF-8 encoding is supported.
 */
bool flv_supports_utf8(void);

#endif /* FLAVOR_CORE_FLV_H */
