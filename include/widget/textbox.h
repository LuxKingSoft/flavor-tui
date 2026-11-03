#ifndef FLAVOR_TEXTBOX_H
#define FLAVOR_TEXTBOX_H

#include "widget.h"
#include "scrollbar.h"

/*
 * widget/textbox.h - Generic, highly configurable text input.
 *
 * The textbox supports multiple wrapping modes and optional scrollbars.
 * It can be used as a single-line input (no wrap, no scrollbars), a
 * multi-line editor (word wrap, vertical scrollbar), or a code editor
 * (no wrap, both scrollbars).
 *
 * Wrapping modes (mutually exclusive):
 *   - FLV_TEXTBOX_WORD_WRAP: Breaks lines at the last space before the edge.
 *   - FLV_TEXTBOX_LINE_WRAP: Breaks lines exactly at the edge (ignores spaces).
 *   - If neither is set, text does not wrap horizontally. Instead, a
 *     horizontal scrollbar (if enabled) appears.
 *
 * Scrollbar flags (can be combined with bitwise OR):
 *   - FLV_TEXTBOX_HSCROLL: Show a horizontal scrollbar if the text exceeds the width.
 *   - FLV_TEXTBOX_VSCROLL: Show a vertical scrollbar if the lines exceed the height.
 *
 * If a scrollbar is disabled, the user can still navigate the hidden
 * text using the arrow keys, which auto-scrolls the view without
 * displaying a visual scrollbar.
 */

typedef enum {
	FLV_TEXTBOX_WORD_WRAP        = 1 << 0,
	FLV_TEXTBOX_LINE_WRAP        = 1 << 1,
	FLV_TEXTBOX_HSCROLL          = 1 << 2,
	FLV_TEXTBOX_VSCROLL          = 1 << 3,
	FLV_TEXTBOX_SINGLE_LINE      = 1 << 4,  /* Forces single-line behavior
											   ( no Enter, no Up/Down)       */
	FLV_TEXTBOX_VERTICAL_CENTER  = 1 << 5   /* Centers text vertically (for
											   1-line inputs)                 */
} flv_textbox_flags;

typedef struct flv_textbox {
	flv_widget base;

	/* --- Text buffer ------------------------------------------------- */
	char      *buffer;          /* owned; NUL-terminated                 */
	int        len;             /* length in bytes, excluding NUL        */
	int        cap;             /* allocated capacity                    */

	/* --- Cursor and scrolling ---------------------------------------- */
	int        cursor_pos;      /* byte offset from start of buffer      */
	int        scroll_x;        /* horizontal scroll offset (columns)    */
	int        scroll_y;        /* vertical scroll offset (visual lines) */

	/* --- Configuration ----------------------------------------------- */
	int        flags;
	unsigned   caret_char;      /* Character used for the cursor, e.g., '_' or '|' */

	/* --- Scrollbars -------------------------------------------------- */
	flv_scrollbar *hscroll;
	flv_scrollbar *vscroll;

} flv_textbox;

/*
 * flv_textbox_new - Allocate a textbox with the given dimensions and flags.
 * Returns NULL on OOM.
 */
flv_textbox *flv_textbox_new(int width, int height, int flags);

/*
 * flv_textbox_set_text - Replace the buffer contents.
 * The cursor moves to the end of the new text. The string is copied.
 */
void flv_textbox_set_text(flv_textbox *tb, const char *text);

/*
 * flv_textbox_get_text - Return the current text.
 * The pointer belongs to the textbox; do not free it. It remains valid
 * until the next mutation.
 */
const char *flv_textbox_get_text(const flv_textbox *tb);

/*
 * flv_textbox_set_flags - Change the wrapping and scrolling behavior at runtime.
 */
void flv_textbox_set_flags(flv_textbox *tb, int flags);

/*
 * flv_textbox_set_caret - Change the cursor character (position indicator character).
 */
void flv_textbox_set_caret(flv_textbox *tb, unsigned caret);

#endif /* FLAVOR_TEXTBOX_H */
