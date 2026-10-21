#ifndef FLAVOR_INPUTAREA_H
#define FLAVOR_INPUTAREA_H

#include "border.h"
#include "widget.h"

/*
 * widget/inputarea.h - Single-line text input.
 *
 * An editable text field with:
 *   - printable character insertion at the cursor
 *   - backspace deletion
 *   - left/right cursor movement
 *   - horizontal scrolling when the text is longer than the field
 *   - mouse click to place the cursor
 *
 * Keyboard:
 *   Keys are only processed when the field has focus. Arrow keys
 *   Up/Down are ignored, because the field is single-line. Arrow
 *   Left/Right move the cursor by one character. Printable ASCII
 *   (32..126) is inserted. Backspace (127 or 8) deletes before the
 *   cursor.
 *
 *   Non-ASCII input (UTF-8 multibyte sequences) is not currently
 *   supported: the buffer is a byte array, and each key inserts
 *   exactly one byte. Extending this to UTF-8 requires a decoder
 *   pass before insertion; the buffer remains bytes, but the cursor
 *   and scroll logic must count codepoints, not bytes.
 *
 * Cursor representation:
 *   The cursor is drawn as an underscore ('_') at the current
 *   position. A blinking cursor via terminal escape codes is not
 *   used, because that would require coordination with the backend
 *   and the current style would be lost on every redraw.
 */

typedef struct tui_inputarea {
	tui_widget base;

	/* --- Text buffer --------------------------------------------- */
	char      *buffer;          /* owned; NUL-terminated          */
	int        len;             /* length in bytes, excluding NUL */
	int        cap;             /* allocated capacity             */

	/* --- Cursor and scrolling ------------------------------------ */
	int        cursor_pos;      /* byte offset from start of buffer */
	int        scroll_x;        /* first visible byte, for clipping */

	/* --- Styles -------------------------------------------------- */
	tui_style  style_normal;
	tui_style  style_focused;

	tui_border_style border;    /* reserved; not drawn yet        */
} tui_inputarea;

/*
 * tui_inputarea_new - Allocate a text field with the given width.
 * The height defaults to 1 cell. Returns NULL on OOM.
 */
tui_inputarea *tui_inputarea_new(int width);

/*
 * tui_inputarea_set_text - Replace the buffer contents.
 * The cursor moves to the end of the new text. The string is copied.
 */
void tui_inputarea_set_text(tui_inputarea *ia, const char *text);

/*
 * tui_inputarea_get_text - Return the current text.
 * The pointer belongs to the field; do not free it. It remains valid
 * until the next mutation (set_text, key input).
 */
const char *tui_inputarea_get_text(const tui_inputarea *ia);

#endif /* FLAVOR_INPUTAREA_H */
