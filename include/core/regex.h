#ifndef FLAVOR_CORE_REGEX_H
#define FLAVOR_CORE_REGEX_H

#include <stddef.h>

/*
 * core/regex.h - Regular expression abstraction over PCRE2.
 *
 * flavor uses PCRE2 (BSD-3-Clause, no copyleft) for full-featured
 * regular expression matching: Unicode, lookarounds, backreferences,
 * named groups, lazy quantifiers, JIT (not enabled here). This header
 * hides the PCRE2 API behind an opaque flv_regex so that:
 *
 *   - widget code (textbox, future validators) never sees <pcre2.h>;
 *   - the backend can be swapped (nanoregex, RE2, PCRE1, ...) without
 *     touching consumers;
 *   - POSIX and Windows builds link the same API with the same
 *     behavior.
 *
 * Threading:
 *   A compiled flv_regex is immutable after flv_regex_compile()
 *   returns, so it may be shared between threads for matching.
 *   Compilation and flv_regex_free() are NOT thread-safe with
 *   respect to the same instance.
 *
 * Unicode:
 *   Patterns and subjects are always interpreted as UTF-8. PCRE2_UTF
 *   and PCRE2_UCP are enabled unconditionally at compile time, so
 *   character classes like \w, \d, \s follow Unicode properties
 *   rather than ASCII. This matches HTML5 pattern semantics and the
 *   rest of the toolkit (which is UTF-8 end to end).
 */

typedef struct flv_regex flv_regex;

/* ------------------------------------------------------------------ */
/*  Compile flags                                                      */
/*                                                                     */
/*  A small, stable subset of the PCRE2 option set. These map to the   */
/*  corresponding PCRE2_* flags internally. Widgets that do not care   */
/*  about a specific option can pass 0.                                */
/* ------------------------------------------------------------------ */

#define FLV_REGEX_CASELESS   0x0001u   /* case-insensitive matching          */
#define FLV_REGEX_MULTILINE  0x0002u   /* ^ / $ match at line boundaries     */
#define FLV_REGEX_DOTALL     0x0004u   /* '.' matches newline                */
#define FLV_REGEX_ANCHORED   0x0008u   /* match must start at position 0     */

/*
 * flv_regex_supported - Whether the regex backend is compiled in.
 *
 * Returns 1 if flv_regex_compile() can succeed (PCRE2 was found at
 * build time), 0 otherwise. When 0, flv_regex_compile() always
 * returns NULL, flv_regex_match() always returns -1, and
 * flv_regex_free() is a no-op.
 *
 * Applications that use patterns should check this once at startup
 * and either:
 *   - fall back to a validator callback, or
 *   - surface a clear error to the user ("this build has no regex
 *     support").
 *
 * The rest of the toolkit works identically with or without a
 * regex backend; only pattern validation on textboxes depends on
 * it.
 */
int flv_regex_supported(void);

/*
 * flv_regex_compile - Compile a UTF-8 pattern.
 *
 * `pattern`  : NUL-terminated UTF-8 string.
 * `options`  : bitwise OR of FLV_REGEX_* flags, or 0.
 * `errbuf`   : optional buffer that receives a NUL-terminated,
 *              human-readable error message on failure.
 * `errbuf_size`: size of `errbuf` in bytes. Ignored if `errbuf` is NULL.
 *
 * Returns a heap-allocated flv_regex on success, NULL on failure
 * (invalid pattern, invalid UTF-8 in the pattern, or OOM). On
 * failure the caller may inspect `errbuf` to surface a diagnostic
 * to the user.
 *
 * The returned handle must be released with flv_regex_free().
 */
flv_regex *flv_regex_compile(const char *pattern, int options,
                             char *errbuf, size_t errbuf_size);

/*
 * flv_regex_match - Test whether `subject` matches the pattern.
 *
 * Follows POSIX regexec semantics for the return value:
 *   0   : the subject matches the pattern
 *  -1   : no match, NULL arguments, or an internal error
 *
 * The match is unanchored by default (any substring match wins), the
 * same default as PCRE2, POSIX regexec, and JavaScript's RegExp.test.
 * To require a full-string match, wrap the pattern yourself with
 * ^...$ or compile with FLV_REGEX_ANCHORED and add $ at the end.
 *
 * The subject must be valid UTF-8. If it is not, PCRE2 returns an
 * error code and this function returns -1.
 */
int flv_regex_match(const flv_regex *re, const char *subject);

/*
 * flv_regex_free - Release a compiled regex. Safe with NULL.
 */
void flv_regex_free(flv_regex *re);

#endif /* FLAVOR_CORE_REGEX_H */
