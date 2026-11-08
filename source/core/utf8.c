#include "core/utf8.h"

/*
 * utf8.c - Implementation of minimal UTF-8 decoding utilities.
 *
 * These functions bridge the gap between byte-oriented C strings and
 * terminal cells (one cell per Unicode codepoint). They are used by
 * widgets to align text, truncate strings, and advance the cursor by
 * visual characters instead of bytes.
 */

/*
 * flv_utf8_decode_next - Read the next codepoint from a UTF-8 string.
 *
 * Advances the pointer `*p` past the decoded character. The decoding
 * follows the standard UTF-8 bit patterns:
 *
 *   1 byte : 0xxxxxxx
 *   2 bytes: 110xxxxx 10xxxxxx
 *   3 bytes: 1110xxxx 10xxxxxx 10xxxxxx
 *   4 bytes: 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
 *
 * Returns the Unicode codepoint. Returns 0 if the string has ended.
 * Returns 0xFFFD (Unicode replacement character) on malformed
 * sequences, advancing the pointer by one byte to resynchronize.
 */
unsigned flv_utf8_decode_next(const char **p)
{
	const unsigned char *s = (const unsigned char *)*p;
	if (!*s) return 0;

	unsigned cp;
	int extra;

	/* Determine the sequence length based on the leading bits */
	if      ((*s & 0x80) == 0x00) { cp =  *s;        extra = 0; }
	else if ((*s & 0xE0) == 0xC0) { cp =  *s & 0x1F; extra = 1; }
	else if ((*s & 0xF0) == 0xE0) { cp =  *s & 0x0F; extra = 2; }
	else if ((*s & 0xF8) == 0xF0) { cp =  *s & 0x07; extra = 3; }
	else                          { *p += 1; return 0xFFFD; } /* Invalid leading byte */

		s++;
		for (int i = 0; i < extra; i++) {
			/* Check for continuation byte format (10xxxxxx) */
			if ((*s & 0xC0) != 0x80) {
				*p += 1;
				return 0xFFFD;
			}
			cp = (cp << 6) | (*s & 0x3F);
			s++;
		}

		*p += extra + 1;
		return cp;
}

/*
 * flv_utf8_strlen - Count the number of visual characters (codepoints).
 *
 * Use this instead of strlen() when you need to know how many terminal
 * cells a string will occupy. The function iterates over the string
 * decoding each codepoint and incrementing a counter.
 */
int flv_utf8_strlen(const char *str)
{
	int n = 0;
	const char *p = str;
	while (*p) {
		flv_utf8_decode_next(&p);
		n++;
	}
	return n;
}

/*
 * flv_utf8_skip_n - Skip `n` visual characters.
 *
 * Returns a pointer to the character after skipping `n` codepoints.
 * If the string is shorter than `n`, returns a pointer to the NUL
 * terminator. Useful for left-truncation (e.g., adding "..." at the
 * start of a string).
 */
const char *flv_utf8_skip_n(const char *str, int n)
{
	const char *p = str;
	for (int i = 0; i < n && *p; i++) {
		flv_utf8_decode_next(&p);
	}
	return p;
}

int flv_utf8_prev(const char *str, int current_pos)
{
	if (current_pos <= 0) return 0;

	int i = current_pos - 1;
	/* Move backwards while the byte is a continuation byte (10xxxxxx) */
	while (i > 0 && (str[i] & 0xC0) == 0x80)
	{
		i--;
	}
	return i;
}

int flv_utf8_encode(unsigned cp, char *buf)
{
	if (cp < 0x80)
	{
		buf[0] = cp;
		return 1;
	}
	else if (cp < 0x800)
	{
		buf[0] = 0xC0 | (cp >> 6);
		buf[1] = 0x80 | (cp & 0x3F);
		return 2;
	}
	else if (cp < 0x10000)
	{
		buf[0] = 0xE0 | (cp >> 12);
		buf[1] = 0x80 | ((cp >> 6) & 0x3F);
		buf[2] = 0x80 | (cp & 0x3F);
		return 3;
	}
	else if (cp < 0x110000)
	{
		buf[0] = 0xF0 | (cp >> 18);
		buf[1] = 0x80 | ((cp >> 12) & 0x3F);
		buf[2] = 0x80 | ((cp >> 6) & 0x3F);
		buf[3] = 0x80 | (cp & 0x3F);
		return 4;
	}
	return 0;
}
