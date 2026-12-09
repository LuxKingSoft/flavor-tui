#ifndef FLAVOR_ERROR_H
#define FLAVOR_ERROR_H

/*
 * core/error.h - Error codes for flavorcurses.
 *
 * This library is purely a UI toolkit. It does not perform file I/O,
 * network operations, or thread management. Therefore, the error
 * codes are limited to what a UI library actually needs:
 *
 *   - FLV_OK:           Everything went fine.
 *   - FLV_INVALID_ARG:  A NULL pointer, an out-of-bounds value, or
 *                       an invalid codepoint was passed to a function.
 *   - FLV_NO_MEMORY:    malloc() or realloc() failed.
 *   - FLV_END:          An iterator or stream reached its end. This
 *                       is not an error, but a signal to stop looping.
 *   - FLV_UNKNOWN:      Catch-all for unexpected states.
 *
 * The file-system and thread error codes from earlier versions were
 * removed because they belonged to the application layer, not to the
 * UI toolkit.
 */

/*
 * flv_error - Error codes returned by library functions.
 */
typedef enum {
	FLV_OK = 0,           /* success                                   */
	FLV_END,              /* end of stream; not a failure              */
	FLV_INVALID_ARG,      /* NULL pointer, empty string, bad range     */
	FLV_NO_MEMORY,        /* malloc/realloc returned NULL              */
	FLV_NOT_SUPPORTED,    /* operation unavailable in this build       */
	FLV_UNKNOWN           /* catch-all for unmapped errors             */
} flv_error;

/*
 * flv_strerror - Return a human-readable description of `code`.
 *
 * The returned pointer is a static string constant. It never returns
 * NULL and is thread-safe.
 */
const char *flv_strerror(flv_error code);

#endif /* FLAVOR_ERROR_H */
