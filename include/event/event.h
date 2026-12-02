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

/*
 * flv_event_kind - Kinds of widget-level events.
 *
 * Used by flv_widget_add_event_listener() and
 * flv_widget_remove_event_listener() to identify the slot being
 * (un)subscribed. The set is closed; adding a new event requires
 * adding a new enum value AND a new callback field on flv_widget
 * (or migrating to the listener-array model described in the
 * migration notes).
 *
 * These are NOT the same as flv_event_type. flv_event_type is the
 * backend's notion of "what kind of raw event arrived" (key, mouse,
 * resize, none). flv_event_kind is the widget API's notion of
 * "which callback slot to (un)subscribe".
 */
typedef enum {
    FLV_EVENT_FOCUS_IN = 0,
    FLV_EVENT_FOCUS_OUT,
    FLV_EVENT_CONTENT_CHANGE,
    FLV_EVENT_CLICK
} flv_event_kind;

#endif /* FLAVOR_EVENT_EVENT_H */
