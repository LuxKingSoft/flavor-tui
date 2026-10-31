#include "core/utf8.h"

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

const char *flv_utf8_skip_n(const char *str, int n)
{
	const char *p = str;
	for (int i = 0; i < n && *p; i++) {
		flv_utf8_decode_next(&p);
	}
	return p;
}
