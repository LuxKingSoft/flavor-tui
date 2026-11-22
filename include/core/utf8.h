#ifndef FLAVOR_UTF8_H
#define FLAVOR_UTF8_H

/*
 * core/utf8.h - Minimal UTF-8 decoding utilities.
 *
 * Why this exists:
 *   C strings are arrays of bytes. A single visible character (codepoint)
 *   can take up to 4 bytes in UTF-8. Terminals, however, draw on a grid
 *   of cells where 1 cell = 1 codepoint.
 *
 *   Standard functions like strlen() count bytes, not visible characters.
 *   Using them to align text or truncate strings would lead to broken
 *   rendering (e.g., cutting a 2-byte character in half, or miscounting
 *   the width of a string).
 *
 *   These utilities bridge the gap by decoding bytes into visual codepoints.
 */

#include <stddef.h>

/*
 * flv_utf8_decode_next - Read the next codepoint from a UTF-8 string.
 *
 * Advances the pointer `*str` past the decoded character.
 *
 * Returns the Unicode codepoint (e.g., 0x2502 for '│').
 * Returns 0 if the string has ended.
 * Returns 0xFFFD (Unicode replacement character) on malformed sequences.
 */
unsigned flv_utf8_decode_next(const char **str);

/*
 * flv_utf8_strlen - Count the number of visual characters (codepoints).
 *
 * Use this instead of strlen() when you need to know how many terminal
 * cells a string will occupy.
 */
int flv_utf8_strlen(const char *str);

int flv_utf8_strlen_n(const char *str, int max_bytes);

/*
 * flv_utf8_skip_n - Skip `n` visual characters.
 *
 * Returns a pointer to the character after skipping `n` codepoints.
 * If the string is shorter than `n`, returns a pointer to the NUL
 * terminator. Useful for left-truncation (e.g., adding "..." at the start).
 */
const char *flv_utf8_skip_n(const char *str, int n);

/*
 * flv_utf8_prev - Find the start byte of the previous codepoint.
 *
 * Given a string and a byte offset `current_pos`, this function moves
 * backwards over any UTF-8 continuation bytes (10xxxxxx) to find the
 * start of the previous character. Used for moving the cursor left
 * or handling backspace in a Unicode-aware way.
 */
int flv_utf8_prev(const char *str, int current_pos);

/*
 * flv_utf8_encode - Encode a Unicode codepoint into UTF-8.
 *
 * Writes the encoded bytes into `buf` (which must be at least 4 bytes).
 * Returns the number of bytes written (1 to 4).
 */
int flv_utf8_encode(unsigned cp, char *buf);

/*
 * flv_utf8_to_upper - Convert a UTF-8 string to uppercase.
 *
 * Converts each Unicode codepoint using the system's locale rules
 * (towupper). Works for Latin (Spanish, English, etc.), Cyrillic
 * (Russian), Greek, and other alphabets with case distinction.
 *
 * Ideographic scripts (Chinese, Japanese) and abjads (Arabic, Hebrew)
 * do not have case and are copied unchanged.
 *
 * `dest` must be large enough to hold the result. UTF-8 uppercasing
 * can change the byte length.
 *
 * Returns the number of bytes written (excluding the NUL terminator),
 * or -1 on error or if the buffer is too small.
 */
int flv_utf8_to_upper(const char *src, char *dest, size_t dest_size);

/*
 * flv_utf8_to_lower - Convert a UTF-8 string to lowercase.
 *
 * Same rules as flv_utf8_to_upper.
 */
int flv_utf8_to_lower(const char *src, char *dest, size_t dest_size);

#endif /* FLAVOR_UTF8_H */
