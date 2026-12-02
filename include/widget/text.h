#ifndef FLAVOR_TEXT_H
#define FLAVOR_TEXT_H

#include "widget.h"

/*
 * widget/text.h - Static, multi-line, optionally-interactive text widget.
 *
 * Displays one or more lines of UTF-8 text inside a container
 * (form, layout, window). It is not editable, but unlike a pure
 * "label" it *can* participate in the event model:
 *
 *   - Focusable on demand (tab_stop = 0 by default; opt in with
 *     flv_text_set_focusable()).
 *   - Hoverable (base.hovered is updated by the standard mouse
 *     dispatch; the theme's hover state is used automatically).
 *   - Clickable (base.on_click fires on CLICK when focused or
 *     clicked directly).
 *
 * Background semantics (matches HTML inline elements):
 *   - The default background is FLV_COLOR_TRANSPARENT: characters
 *     are drawn without touching the cell's existing bg, so a text
 *     widget inside a colored form blends in. Empty columns of a
 *     line are not touched at all (no iteration, no fill).
 *   - If the user assigns a concrete bg (palette index, RGB hex or
 *     FLV_COLOR_DEFAULT), the widget paints the *inline box* of the
 *     text (from the first to the last drawn column of each line),
 *     not the full rect. Same rule as a <span> in HTML.
 *   - Empty trailing columns are never painted, regardless of the
 *     bg, because there is nothing there to draw and the cell is
 *     already correct.
 *
 * Multi-line:
 *   Lines are separated by '\n'. Each line is drawn independently
 *   with the configured horizontal alignment. Word wrap is NOT
 *   supported; for wrapped text use flv_textbox or pre-split the
 *   string.
 *
 * Overflow:
 *   When a line is wider than rect.w, it is clipped from the right
 *   with an ellipsis "...". Disable with flv_text_set_ellipsis(t,0).
 *   If rect.w < 4, no ellipsis is drawn (no room for "... + text").
 *
 * Height:
 *   rect.h controls how many lines fit. Lines beyond rect.h are
 *   not drawn. Set it explicitly after creation, or let the parent
 *   container size it.
 *
 * Click behavior:
 *   This widget does not allow click flash effect by default. If you want
 *   particularly this effect in a widget of this type, you should assign
 *   theme.pressed to a style that differs from theme.normal, e.g.:
 *
 *       text->base.theme.pressed.bg.attrs |= FLV_ATTR_REVERSE;
 *
 */
typedef enum {
    FLV_TEXT_ALIGN_LEFT   = 0,
    FLV_TEXT_ALIGN_CENTER = 1,
    FLV_TEXT_ALIGN_RIGHT  = 2
} flv_text_align;

typedef struct {
    flv_widget      base;
    char           *text;       /* owned, UTF-8, NUL-terminated, may be NULL */
    flv_text_align  align;      /* default FLV_TEXT_ALIGN_LEFT */
    int             ellipsis;   /* 1 (default) = append "..." on clip */
} flv_text;

/*
 * flv_text_new - Create a text widget.
 *
 * `text` may be NULL (empty widget; add text later).
 * The widget starts with rect = (0, 0, 0, 1), tab_stop = 0,
 * enabled = 1, hovered = 0, focused = 0. It has no border by
 * default and a TRANSPARENT background, so it blends into a
 * colored parent.
 *
 * Returns NULL on allocation failure.
 */
flv_text *flv_text_new(const char *text);

/*
 * flv_text_set_text - Replace the buffer contents.
 * `text == NULL` clears it. Fires on_content_change.
 */
void flv_text_set_text(flv_text *t, const char *text);

/*
 * flv_text_append_text - Append `text` to the current buffer.
 * Use "\n" to add new lines. No-ops on NULL/empty or OOM.
 * Fires on_content_change.
 */
void flv_text_append_text(flv_text *t, const char *text);

/*
 * flv_text_get_text - Return a pointer to the current buffer.
 * Pointer is owned by the widget; valid until next mutation.
 * Returns NULL for an empty widget.
 */
const char *flv_text_get_text(const flv_text *t);

/*
 * flv_text_set_align - Per-line horizontal alignment.
 */
void flv_text_set_align(flv_text *t, flv_text_align align);

/*
 * flv_text_set_ellipsis - Enable or disable "..." on clipping.
 */
void flv_text_set_ellipsis(flv_text *t, int enable);

/*
 * flv_text_set_focusable - Opt in/out of Tab navigation.
 *
 * Default is 0 (like a label). Set to 1 to make it a normal tab
 * stop; the theme's focused state will then be used while focused
 * and base.on_click will be able to fire on Enter/Space (the text
 * widget itself does not define Enter/Space handling; attach an
 * on_click callback if you want activation behavior).
 */
void flv_text_set_focusable(flv_text *t, int focusable);

#endif /* FLAVOR_TEXT_H */
