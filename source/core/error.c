#include "core/error.h"

/*
 * error.c - Implementation of error code to string mapping.
 *
 * Provides a single function to convert an flv_error value into a
 * human-readable string. The strings are compile-time constants and
 * are not localized; applications that need localized messages should
 * switch on the flv_error value directly.
 */

/*
 * flv_strerror - Map an error code to a human-readable string.
 *
 * The strings are compile-time constants. They are not translated;
 * localizing them would require per-thread state and a lot of
 * plumbing for a benefit that most callers do not need. If an
 * application needs localized messages, it should switch on the
 * flv_error value directly.
 */
const char *flv_strerror(flv_error code)
{
	switch (code) {
		case FLV_OK:            return "no error";
		case FLV_END:           return "end of stream";
		case FLV_INVALID_ARG:   return "invalid argument";
		case FLV_NO_MEMORY:     return "out of memory";
		case FLV_NOT_SUPPORTED: return "operation not supported by this build";
		default:                return "unknown error";
	}
}
