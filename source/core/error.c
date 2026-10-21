#include "core/error.h"

/*
 * flavor_strerror - Map an error code to a human-readable string.
 *
 * The strings are compile-time constants. They are not translated;
 * localizing them would require per-thread state and a lot of
 * plumbing for a benefit that most callers do not need. If an
 * application needs localized messages, it should switch on the
 * flavor_error value directly.
 */
const char *flavor_strerror(flavor_error code)
{
	switch (code) {
		case FLV_OK:            return "no error";
		case FLV_END:           return "end of stream";
		case FLV_INVALID_ARG:   return "invalid argument";
		case FLV_NO_MEMORY:     return "out of memory";
		default:                return "unknown error";
	}
}
