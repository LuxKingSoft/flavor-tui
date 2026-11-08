#ifndef FLAVOR_EVENT_EVENT_H
#define FLAVOR_EVENT_EVENT_H

/*
 * event/event.h - Platform-independent event definitions.
 *
 * This header defines the raw input types that the backend produces
 * and the semantic events that widgets consume.
 */

/* --- Raw Backend Events ------------------------------------------- */

typedef enum {
    FLV_EV_KEY,
    FLV_EV_MOUSE,
    FLV_EV_RESIZE,
    FLV_EV_NONE
} flv_event_type;

/* --- Widget-level Semantic Events --------------------------------- */

/*
 * flv_mouse_event - Event kind delivered to widgets.
 *
 * MOVE    : pointer motion. Used to update hover states.
 * CLICK   : a complete click (press + release on the same cell).
 * PRESS   : button pressed down. Needed for drag interactions.
 * RELEASE : button released. Needed to end a drag.
 */
typedef enum {
    FLV_MOUSE_EVENT_CLICK,
    FLV_MOUSE_EVENT_MOVE,
    FLV_MOUSE_EVENT_PRESS,
    FLV_MOUSE_EVENT_RELEASE
} flv_mouse_event;

/* --- The Universal Event Structure -------------------------------- */

/*
 * flv_event - The universal structure passed from the backend to the app.
 *
 * `type`: What kind of event this is.
 * `key`: The key code (from event/keys.h), if type is FLV_EV_KEY.
 * `mouse_ev`: The mouse action (from flv_mouse_event), if type is FLV_EV_MOUSE.
 * `mouse_x`, `mouse_y`: Absolute terminal coordinates, if type is FLV_EV_MOUSE.
 */
typedef struct {
    flv_event_type  type;
    int             key;
    flv_mouse_event mouse_ev;
    int             mouse_x;
    int             mouse_y;
} flv_event;

#endif /* FLAVOR_EVENT_EVENT_H */
