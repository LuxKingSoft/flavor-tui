#ifndef FLAVOR_CORE_FLV_H
#define FLAVOR_CORE_FLV_H

#include <stdbool.h>
#include "canvas.h"
#include "event/event.h"
#include "event/keys.h"

/*
 * core/flv.h - Main entry point for the flavorcurses toolkit.
 *
 * This header exposes the lifecycle and rendering functions. The
 * implementation is provided by the platform-specific backend
 * (e.g., flv_backend_linux.c). The application should not care
 * about which backend is being used.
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
 */
void flv_wait_event(flv_event *ev);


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
