#ifndef FLAVOR_TEXTBOX_H
#define FLAVOR_TEXTBOX_H

#include "widget.h"
#include "scrollbar.h"
#include "core/validity.h"
#include "core/regex.h"

/*
 * widget/textbox.h - Generic, highly configurable text input.
 *
 * The textbox supports multiple wrapping modes, optional scrollbars,
 * and single-line restrictions. It can be used as a single-line input
 * (no wrap, no scrollbars), a multi-line editor (word wrap, vertical
 * scrollbar), or a code editor (no wrap, both scrollbars).
 *
 * Wrapping modes (mutually exclusive):
 *   - FLV_TEXTBOX_WORD_WRAP: Breaks lines at the last space before the edge.
 *   - FLV_TEXTBOX_LINE_WRAP: Breaks lines exactly at the edge (ignores spaces).
 *   - If neither is set, text does not wrap horizontally. Instead, a
 *     horizontal scrollbar (if enabled) appears.
 *
 * Scrollbar flags (can be combined with bitwise OR):
 *   - FLV_TEXTBOX_HSCROLL: Show a horizontal scrollbar if text exceeds width.
 *   - FLV_TEXTBOX_VSCROLL: Show a vertical scrollbar if lines exceed height.
 *
 * Click behavior:
 *   A left click repositions the cursor to the clicked cell and
 *   fires base.on_click if assigned. The textbox does NOT flash on
 *   click: its theme.active is equal to theme.normal by default.
 *
 *   To enable a click flash, assign theme.active to a style that
 *   differs from theme.normal, e.g.:
 *
 *       tb->base.theme.active.bg.attrs |= FLV_ATTR_REVERSE;
 *
 *   The click still repositions the cursor and fires on_click; the
 *   flash is purely a visual side-effect.
 *
 * If a scrollbar is disabled via flags, the user can still navigate the
 * hidden text using the arrow keys. The widget will auto-scroll the view
 * internally without displaying a visual scrollbar.
 */

/*
 * flv_textbox_flags - Configuration flags for the textbox.
 *
 * SINGLE_LINE interaction with other flags:
 *
 *   SINGLE_LINE disables every wrap and scroll flag, because a
 *   single-line input always has exactly one visual line and never
 *   shows a scrollbar. In particular, when SINGLE_LINE is set:
 *
 *     - FLV_TEXTBOX_WORD_WRAP     ignored
 *     - FLV_TEXTBOX_LINE_WRAP     ignored
 *     - FLV_TEXTBOX_HSCROLL       ignored (no scrollbar is created)
 *     - FLV_TEXTBOX_VSCROLL       ignored (no scrollbar is created)
 *     - FLV_TEXTBOX_VERTICAL_CENTER  still honored (a tall input
 *                                    can center its single line)
 *
 *   The textbox will still auto-scroll horizontally via the arrow
 *   keys so the cursor stays visible; only the *visual* scrollbar
 *   and the wrap-on-EOF behavior are disabled. If you want any of
 *   the masked flags to take effect, clear SINGLE_LINE first and
 *   pass them again to flv_textbox_set_flags().
 *
 *   Internally, flv_textbox_new() and flv_textbox_set_flags() mask
 *   the incompatible flags out of `tb->flags` before storing them,
 *   so `tb->flags` always reflects the effective behavior and no
 *   scrollbar objects are allocated that would never be drawn.
 *
 *
 * Arrow key navigation in multi-line mode:
 *
 *   LEFT / RIGHT    move the cursor by one codepoint.
 *   HOME / END      move to the beginning / end of the current
 *                   visual line (no wrap to document start/end).
 *   UP / DOWN       move the cursor by one visual line. When the
 *                   cursor is already on the first (UP) or last
 *                   (DOWN) visual line of the buffer, the key
 *                   bubbles up to the container (returns 0) so
 *                   the parent form can move focus to the previous
 *                   or next field. This matches the "boundary
 *                   pass-through" behavior of every code editor at
 *                   the start/end of the buffer, and lets a user
 *                   navigate a form with arrow keys even when one
 *                   of its fields is a multi-line textarea.
 *
 *   PAGE_UP / PAGE_DOWN  scroll the cursor by one viewport height
 *                   INSIDE the textbox (they do not bubble up).
 *
 *   SINGLE_LINE is a special case: it has only one visual line, so
 *   UP / DOWN / PAGE_UP / PAGE_DOWN always bubble up (no cursor
 *   movement is possible).
 *
 * If you need an editor that NEVER gives up arrow keys (e.g. an
 * embedded code editor inside a form that should trap all
 * navigation), wrap it in a custom widget or post-process keys
 * before they reach the textbox. No flag is provided because the
 * boundary-pass-through behavior is what 99% of form fields want.
 */
typedef enum {
	FLV_TEXTBOX_WORD_WRAP        = 1 << 0,  /* Break lines at word boundaries  */
	FLV_TEXTBOX_LINE_WRAP        = 1 << 1,  /* Break lines at the exact edge   */
	FLV_TEXTBOX_HSCROLL          = 1 << 2,  /* Enable horizontal scrollbar     */
	FLV_TEXTBOX_VSCROLL          = 1 << 3,  /* Enable vertical scrollbar       */
	FLV_TEXTBOX_SINGLE_LINE      = 1 << 4,  /* Forces single-line behavior:
											   ignores Enter, Up, Down,
											   and masks out wrap/scroll flags */
	FLV_TEXTBOX_VERTICAL_CENTER  = 1 << 5   /* Centers text vertically within
											   the viewport (useful for inputs
											   with a height > 1)              */
} flv_textbox_flags;

/*
 * Forward declaration.
 */
typedef struct flv_textbox flv_textbox;

/*
 * flv_textbox_insert_fn - Callback fired before a character is inserted.
 *
 * `self` : The textbox receiving the input.
 * `codepoint` : The Unicode codepoint that is about to be inserted.
 * `user` : User context.
 *
 * Return 1 to CONSUME the event (the textbox will NOT insert the character).
 * Return 0 to let the textbox insert it normally.
 *
 * This allows the user to implement IMEs, auto-correction, or
 * language-specific rules (e.g., replacing 'ß' with "SS").
 */
typedef int (*flv_textbox_insert_fn)(flv_textbox *self, unsigned int codepoint,
									 void *user);

/*
 * flv_textbox_input_type - Semantic type of the input value.
 *
 * Mirrors the HTML5 `type` attribute subset that makes sense in a
 * text input. The type is primarily a validation hint: it tells
 * flv_textbox_check_validity() which set of rules to run. The one
 * exception is PASSWORD, which additionally sets the default mask
 * character to '*' (see the per-value comment below).
 */
typedef enum {
	FLV_TEXTBOX_TYPE_TEXT = 0,
	FLV_TEXTBOX_TYPE_EMAIL,
	FLV_TEXTBOX_TYPE_URL,
	FLV_TEXTBOX_TYPE_NUMBER,
	FLV_TEXTBOX_TYPE_PASSWORD   /* Two effects: validate and mask text */
} flv_textbox_input_type;

/*
 * flv_textbox_validator_fn - Custom validation callback.
 *
 * Invoked after the built-in rules have passed. Return FLV_OK to
 * accept, or FLV_INVALID_ARG to reject. If rejected, *out_msg (if
 * non-NULL) must be set to a static or user-owned string that the
 * caller can display.
 */
typedef flv_error (*flv_textbox_validator_fn)(flv_textbox *tb,
											  const char *text,
											  const char **out_msg,
											  void *user);

/*
 * flv_textbox - The textbox widget structure.
 */
struct flv_textbox {
	flv_widget base;

	/* --- Text buffer ---------------------------------------------------   */
	char      *buffer;          /* Owned, NUL-terminated byte buffer         */
	int        len;             /* Current length in bytes (excluding NUL)   */
	int        cap;             /* Total allocated capacity in bytes         */

	/* --- Cursor and scrolling ------------------------------------------   */
	int        cursor_pos;      /* Byte offset from the start of the buffer  */
	int        scroll_x;        /* Horizontal scroll offset (in columns)     */
	int        scroll_y;        /* Vertical scroll offset (in visual lines)  */

	/* --- Configuration -------------------------------------------------   */
	int        flags;           /* Bitwise OR of flv_textbox_flags           */
	unsigned   caret_char;      /* Character used for the cursor (e.g., '|') */
	unsigned   mask_char;       /* 0 = show real chars; else show this       */

	/* --- Granular Events ----------------------------------------------    */
	flv_textbox_insert_fn on_before_insert;
	void                 *on_before_insert_user;

	/* --- Scrollbars ----------------------------------------------------   */
	flv_scrollbar *hscroll;     /* Owned horizontal scrollbar (or NULL)      */
	flv_scrollbar *vscroll;     /* Owned vertical scrollbar (or NULL)        */

	/* --- Validation rules (HTML5-style) ---------------------------------- */
	int                    required;
	int                    minlength;       /* 0 = no minimum */
	int                    maxlength;       /* 0 = no maximum */
	flv_textbox_input_type input_type;
	int                    has_numeric_range;
	int                    num_min;
	int                    num_max;
	int                    num_step;        /* 0 = any value */
	/*
	 * Pattern: at most one of these is active.
	 *
	 *   - `pattern`       : borrowed. The caller compiled it with
	 *                       flv_regex_compile() and must keep it alive
	 *                       for the lifetime of the textbox. The
	 *                       textbox does NOT free it.
	 *
	 *   - `owned_pattern` : owned. Compiled internally by
	 *                       flv_textbox_set_pattern_str(). Freed by
	 *                       flv_textbox_destroy().
	 *
	 * If `pattern` is non-NULL it wins over `owned_pattern`. Both
	 * are opaque flv_regex handles: the textbox never sees the
	 * PCRE2 API, which keeps the pattern backend swappable.
	 */
	const flv_regex          *pattern;
	flv_regex                *owned_pattern;
	flv_textbox_validator_fn  validator;
	void                     *validator_user;
	int                       formnovalidate;
};

/*
 * flv_textbox_new - Allocate and initialize a textbox.
 *
 * Allocates the initial 64-byte text buffer, sets up the widget vtable,
 * and creates the necessary scrollbars based on the provided flags.
 * The default caret character is '|'.
 *
 * `width` : The initial width of the widget in cells.
 * `height`: The initial height of the widget in cells.
 * `flags` : A bitwise OR of flv_textbox_flags to configure behavior.
 *
 * Returns a pointer to the new textbox, or NULL on allocation failure.
 */
flv_textbox *flv_textbox_new(int width, int height, int flags);

/*
 * flv_textbox_set_text - Replace the buffer contents.
 *
 * The provided string is copied into the internal buffer. The cursor
 * is moved to the start of the new text, and scroll offsets are reset.
 * The widget automatically recalculates visibility based on the new content.
 */
void flv_textbox_set_text(flv_textbox *tb, const char *text);

/*
 * flv_textbox_get_text - Return a pointer to the current text buffer.
 *
 * The pointer belongs to the textbox and must NOT be freed by the caller.
 * It remains valid until the next mutation (set_text, key input) occurs.
 * Returns NULL if the textbox is NULL.
 */
const char *flv_textbox_get_text(const flv_textbox *tb);

/*
 * flv_textbox_set_flags - Change the wrapping and scrolling behavior at runtime.
 *
 * This function dynamically reconfigures the textbox. If horizontal or
 * vertical scrolling is enabled or disabled, the corresponding scrollbar
 * widgets are automatically allocated or destroyed to match.
 */
void flv_textbox_set_flags(flv_textbox *tb, int flags);

/*
 * flv_textbox_set_caret - Change the cursor character.
 *
 * The caret character is drawn at the cursor position to indicate where
 * the next character will be inserted. It is visually inserted before
 * the character currently under the cursor, rather than replacing it.
 */
void flv_textbox_set_caret(flv_textbox *tb, unsigned caret);

/*
 * flv_textbox_set_mask_char - Set the mask character for password display.
 *
 * When `mask_char` is non-zero, every character in the buffer is
 * rendered as `mask_char` instead of the actual codepoint. This is
 * the equivalent of HTML5's <input type="password">. The buffer
 * still contains the real characters; only the visual is masked.
 * Caret positioning, scrolling, selection, copy/paste, validation
 * and everything else operates on the real buffer, unchanged.
 *
 * Semantics:
 *   cp == 0     -> disable masking, show the real characters.
 *   cp != 0     -> show cp instead of the real characters.
 *
 * Default after flv_textbox_set_input_type(tb, PASSWORD): '*'.
 * Default for every other type: 0 (no masking).
 *
 * The mask must be a single-cell-width codepoint for the layout
 * math to hold (the textbox assumes one cell per codepoint, same as
 * everywhere else in the toolkit). ASCII '*' and '•' (U+2022, East
 * Asian Width: Ambiguous) are common choices. Asterisks are safer
 * because some terminals render U+2022 as two cells.
 *
 * Typical usage:
 *   flv_textbox_set_input_type(tb, FLV_TEXTBOX_TYPE_PASSWORD); // '*'
 *   flv_textbox_set_mask_char(tb, 0);                          // show
 *   flv_textbox_set_mask_char(tb, '*');                        // hide
 *   flv_textbox_set_mask_char(tb, 0x2022);                     // bullet
 */
void flv_textbox_set_mask_char(flv_textbox *tb, unsigned cp);

/*
 * flv_textbox_get_mask_char - Return the current mask codepoint.
 *
 * Returns 0 if masking is disabled. Safe with NULL.
 */
unsigned flv_textbox_get_mask_char(const flv_textbox *tb);

/*
 * flv_textbox_set_on_before_insert - Register a callback to intercept
 * character insertions.
 *
 * Passing NULL removes the interceptor.
 */
void flv_textbox_set_on_before_insert(flv_textbox *tb,
									  flv_textbox_insert_fn cb, void *user);

/*
 * flv_textbox_insert - Insert a UTF-8 string at the current cursor position.
 *
 * This function updates the cursor position and recalculates the scroll
 * offset automatically, keeping the viewport synchronized.
 */
void flv_textbox_insert(flv_textbox *tb, const char *utf8_text);

/*
 * flv_textbox_delete_back - Delete `count` codepoints before the cursor.
 *
 * This function handles UTF-8 multibyte boundaries correctly and updates
 * the scroll offset.
 */
void flv_textbox_delete_back(flv_textbox *tb, int count);

/*
 * flv_textbox_ensure_visible - Adjust scroll offsets to keep the cursor on screen.
 *
 * Call this after modifying the buffer manually or programmatically to
 * ensure the cursor remains visible.
 */
void flv_textbox_ensure_visible(flv_textbox *tb);

/* --- Rules (mirror HTML5 attributes) ------------------------- */

/*
 * flv_textbox_set_required - Mark the field as required.
 *
 * Mirrors the HTML5 `required` attribute: if the buffer is empty
 * when flv_textbox_check_validity() runs, it sets value_missing.
 * Passing 0 clears the requirement.
 */
void flv_textbox_set_required(flv_textbox *tb, int required);

/*
 * flv_textbox_set_minlength - Set the minimum length in codepoints.
 *
 * Mirrors the HTML5 `minlength` attribute. The check counts
 * codepoints (flv_utf8_strlen), not bytes, so a UTF-8 string of
 * 'ñññ' is 3, not 6. Zero disables the check.
 */
void flv_textbox_set_minlength(flv_textbox *tb, int minlength);

/*
 * flv_textbox_set_maxlength - Set the maximum length in codepoints.
 *
 * Mirrors the HTML5 `maxlength` attribute. Same codepoint semantics
 * as minlength. Zero disables the check. Note: this is a
 * validation-only limit; the textbox still accepts input past the
 * limit, and check_validity reports too_long afterwards. To hard-cap
 * input at the keystroke level, use an on_before_insert interceptor
 * that rejects characters once flv_utf8_strlen(buffer) >= maxlength.
 */
void flv_textbox_set_maxlength(flv_textbox *tb, int maxlength);

/*
 * flv_textbox_set_numeric_range - Set min/max/step for numeric input.
 *
 * Only meaningful when input_type is FLV_TEXTBOX_TYPE_NUMBER. The
 * buffer is parsed with strtod; if parsing fails, check_validity
 * reports bad_input. Otherwise it checks range and (if step > 0)
 * step alignment, mirroring HTML5's min/max/step attributes for
 * <input type="number">.
 *
 * Passing step = 0 disables the step check.
 */
void flv_textbox_set_numeric_range(flv_textbox *tb, int min, int max, int step);

/*
 * flv_textbox_set_input_type - Set the semantic input type.
 *
 * The type affects validation (see flv_textbox_check_validity) and,
 * for FLV_TEXTBOX_TYPE_PASSWORD, the default mask character.
 *
 * PASSWORD side effect: switching to PASSWORD sets mask_char to '*'
 * (matching <input type="password">). Switching to any other type
 * clears mask_char to 0. To use a custom mask or to toggle
 * show-password, call flv_textbox_set_mask_char() AFTER this
 * function; that's the documented "set the type, then override the
 * default" pattern.
 *
 * The type is also a validation hint: flv_textbox_check_validity()
 * runs the type-specific check (email format, URL format, number
 * parse + range, password strength) regardless of mask_char. To
 * decouple the two, use one of these combinations:
 *
 *   - Mask but do not validate:
 *         set_input_type(tb, FLV_TEXTBOX_TYPE_TEXT);
 *         set_mask_char(tb, '*');
 *
 *   - Validate but do not mask:
 *         set_input_type(tb, FLV_TEXTBOX_TYPE_PASSWORD);
 *         set_mask_char(tb, 0);
 *
 * The default `*` is the HTML5 <input type="password"> behavior:
 * mask and validate at the same time.
 */
void flv_textbox_set_input_type(flv_textbox *tb, flv_textbox_input_type type);

/*
 * Pattern: compiled flv_regex. Pass NULL to clear.
 *
 * The caller compiles with flv_regex_compile() and must keep the
 * handle alive for the lifetime of the textbox. The textbox does
 * NOT free borrowed handles; only the ones it created internally
 * via flv_textbox_set_pattern_str().
 */
void flv_textbox_set_pattern(flv_textbox *tb, const flv_regex *re);
flv_error flv_textbox_set_pattern_str(flv_textbox *tb, const char *pattern);

/*
 * flv_textbox_set_validator - Install a custom validation callback.
 *
 * The callback is invoked after every built-in check has passed.
 * Return FLV_OK to accept the value, or any other error code to
 * reject it (the textbox sets custom_error). Passing NULL removes
 * the callback.
 *
 * A common pattern is to use the validator as a fallback when the
 * build has no regex backend (FLV_NOT_SUPPORTED from
 * flv_textbox_set_pattern_str), keeping the same user-visible
 * validation logic without PCRE2.
 */
void flv_textbox_set_validator(flv_textbox *tb,
							   flv_textbox_validator_fn fn, void *user);

/*
 * flv_textbox_set_formnovalidate - Skip the field in form checks.
 *
 * Mirrors HTML5's formnovalidate attribute on a submit button,
 * applied per-field. When 1, flv_form_check_validity() and
 * flv_form_report_validity() skip this textbox. Direct calls to
 * flv_textbox_check_validity() still run every rule.
 */
void flv_textbox_set_formnovalidate(flv_textbox *tb, int skip);

/* --- Validity check ------------------------------------------ */

/*
 * flv_textbox_check_validity - Run all configured rules.
 *
 * Returns a flv_validity_result with the flags that failed and
 * `valid = 1` if everything passed. Does NOT paint anything.
 * The caller decides how to show the error (border color, message
 * widget below the field, etc.), matching the HTML/CSS model.
 */
flv_validity_result flv_textbox_check_validity(flv_textbox *tb);

#endif /* FLAVOR_TEXTBOX_H */
