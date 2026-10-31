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

/*
 * flv_utf8_skip_n - Skip `n` visual characters.
 *
 * Returns a pointer to the character after skipping `n` codepoints.
 * If the string is shorter than `n`, returns a pointer to the NUL
 * terminator. Useful for left-truncation (e.g., adding "..." at the start).
 */
const char *flv_utf8_skip_n(const char *str, int n);

#endif /* FLAVOR_UTF8_H */
