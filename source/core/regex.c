/*
 * regex.c - PCRE2 backend for the flv_regex abstraction, with a
 * no-op fallback when PCRE2 is not available.
 *
 * Two build modes:
 *   - FLV_HAVE_PCRE2 defined (CMake option FLV_USE_PCRE2=ON):
 *     full PCRE2 implementation. Unicode-aware, lookarounds,
 *     backreferences, named groups, lazy quantifiers.
 *   - FLV_HAVE_PCRE2 not defined (FLV_USE_PCRE2=OFF):
 *     stub implementation. Every compile fails, every match
 *     returns -1, flv_regex_supported() returns 0. Consumers that
 *     do not use patterns are unaffected; consumers that do get
 *     FLV_NOT_SUPPORTED from flv_textbox_set_pattern_str() and can
 *     fall back gracefully.
 *
 * PCRE2 is multi-width: the same header can produce 8-bit, 16-bit
 * and 32-bit APIs. You select one by defining PCRE2_CODE_UNIT_WIDTH
 * before including <pcre2.h>. flavor is UTF-8 end to end, so we
 * always use the 8-bit width.
 */

#include "core/regex.h"
#include <stdlib.h>

#ifdef FLV_HAVE_PCRE2

#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>

/* The opaque handle exposed to consumers. */
struct flv_regex {
	pcre2_code *code;
};

flv_regex *flv_regex_compile(const char *pattern, int options,
							 char *errbuf, size_t errbuf_size)
{
	if (errbuf && errbuf_size > 0)
		errbuf[0] = '\0';

	if (!pattern) return NULL;

	/*
	 * UTF and UCP are always on:
	 *   - PCRE2_UTF tells PCRE2 that both the pattern and the
	 *     subject are UTF-8. Without it, regex on UTF-8 text would
	 *     match individual bytes and split multibyte characters.
	 *   - PCRE2_UCP makes \w, \d, \s and case folding use Unicode
	 *     properties, which is what HTML5's pattern attribute does.
	 *
	 * The optional flags come from the FLV_REGEX_* namespace so the
	 * caller never has to include <pcre2.h>.
	 */
	uint32_t pcre2_opts = PCRE2_UTF | PCRE2_UCP;

	if (options & FLV_REGEX_CASELESS)  pcre2_opts |= PCRE2_CASELESS;
	if (options & FLV_REGEX_MULTILINE) pcre2_opts |= PCRE2_MULTILINE;
	if (options & FLV_REGEX_DOTALL)    pcre2_opts |= PCRE2_DOTALL;
	if (options & FLV_REGEX_ANCHORED)  pcre2_opts |= PCRE2_ANCHORED;

	int        errorcode   = 0;
	PCRE2_SIZE erroroffset = 0;

	pcre2_code *code = pcre2_compile((PCRE2_SPTR)pattern, PCRE2_ZERO_TERMINATED,
									 pcre2_opts, &errorcode, &erroroffset, NULL);

	if (!code)
	{
		if (errbuf && errbuf_size > 0)
		{
			/* pcre2_get_error_message writes a NUL-terminated string
			 * into errbuf. The PCRE2_UCHAR cast is required because
			 * PCRE2 treats the buffer as an array of code units,
			 * not plain char. */
			pcre2_get_error_message(errorcode,
									(PCRE2_UCHAR *)errbuf,
									errbuf_size);
		}
		return NULL;
	}

	flv_regex *re = malloc(sizeof(*re));
	if (!re)
	{
		pcre2_code_free(code);
		return NULL;
	}

	re->code = code;
	return re;
}

int flv_regex_match(const flv_regex *re, const char *subject)
{
	if (!re || !re->code || !subject) return -1;

	/*
	 * match_data is allocated per call. For form-field validation
	 * (a match per focus change or per Enter, not per keystroke)
	 * the allocation is negligible. If profiling ever shows this
	 * path as hot, the optimization is to allocate a single
	 * match_data at compile time and reuse it. That would make the
	 * handle non-const and require a mutex for multi-threaded use;
	 * not worth it until it is measured.
	 */
	pcre2_match_data *md =
		pcre2_match_data_create_from_pattern(re->code, NULL);
	if (!md) return -1;

	int rc = pcre2_match(re->code, (PCRE2_SPTR)subject, PCRE2_ZERO_TERMINATED,
						 0, 0, md, NULL);

	pcre2_match_data_free(md);

	/*
	 * pcre2_match returns rc >= 0 on match (number of ovector pairs
	 * set) and rc < 0 on no-match or error (bad UTF-8, OOM, ...).
	 * Both negative cases collapse to -1 here, matching POSIX
	 * regexec's "0 = match, non-zero = no match" convention.
	 */
	return (rc >= 0) ? 0 : -1;
}

void flv_regex_free(flv_regex *re)
{
	if (!re) return;
	if (re->code) pcre2_code_free(re->code);
	free(re);
}

int flv_regex_supported(void) { return 1; }

#else /* !FLV_HAVE_PCRE2 */

/* Stub struct so that the opaque type still exists (callers can
 * hold a flv_regex * and pass it around; they just never get a
 * non-NULL one because compile always fails). */
struct flv_regex { int _unused; };

flv_regex *flv_regex_compile(const char *pattern, int options,
                             char *errbuf, size_t errbuf_size)
{
    (void)pattern; (void)options;
    if (errbuf && errbuf_size > 0)
        errbuf[0] = '\0';
    return NULL;
}

int flv_regex_match(const flv_regex *re, const char *subject)
{
    (void)re; (void)subject;
    return -1;
}

void flv_regex_free(flv_regex *re) { (void)re; }

int flv_regex_supported(void) { return 0; }

#endif /* FLV_HAVE_PCRE2 */
